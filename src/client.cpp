#include <gst/gst.h>
#include <gst/app/gstappsink.h>
#include <QImage>
#include <iostream>
#include <cstdio>
#include <cstring>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#include "client.h"
#include "main_window.h"

int PORT_CLIENT = 8600;
const char *IP_CLIENT = "192.168.31.251";
const char *SERVER_IP = "192.168.31.149"; // IP сервера для отправки сообщений

// ===== ГЛОБАЛЬНЫЕ ОБЪЯВЛЕНИЯ =====
static GstElement *global_pipeline = NULL;

typedef struct
{
    GstElement *pipeline;
    GMainLoop *main_loop;
} BusData;

typedef struct
{
    gchar *filename;
    FILE *file;
    long last_position;
    GMainLoop *main_loop;
    guint timeout_id;
} FileWatcherData;

static gboolean bus_msg_handler(GstBus *bus, GstMessage *msg, gpointer user_data)
{
    BusData *data = (BusData *)user_data;
    GError *err;
    gchar *debug_info;

    switch (GST_MESSAGE_TYPE(msg))
    {
    case GST_MESSAGE_STATE_CHANGED:
        if (GST_MESSAGE_SRC(msg) == GST_OBJECT(data->pipeline))
        {
            GstState old_state, new_state, pending_state;
            gst_message_parse_state_changed(msg, &old_state, &new_state, &pending_state);
            g_print("Pipeline state: %s -> %s (pending: %s)\n",
                    gst_element_state_get_name(old_state),
                    gst_element_state_get_name(new_state),
                    gst_element_state_get_name(pending_state));
        }
        break;
    case GST_MESSAGE_ERROR:
        gst_message_parse_error(msg, &err, &debug_info);
        g_printerr("Error from %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
        g_clear_error(&err);
        g_free(debug_info);
        g_main_loop_quit(data->main_loop);
        break;
    case GST_MESSAGE_EOS:
        g_print("End-Of-Stream reached.\n");
        g_main_loop_quit(data->main_loop);
        break;
    default:
        break;
    }
    return TRUE;
}

static GstFlowReturn on_new_sample_callback(GstAppSink *appsink, gpointer user_data)
{
    GstSample *sample = gst_app_sink_pull_sample(appsink);
    MainWindow *window = (MainWindow *)user_data;

    if (sample)
    {
        GstBuffer *buffer = gst_sample_get_buffer(sample);
        GstMapInfo map;
        if (gst_buffer_map(buffer, &map, GST_MAP_READ))
        {
            GstCaps *caps = gst_sample_get_caps(sample);
            GstStructure *structure = gst_caps_get_structure(caps, 0);
            int width, height;
            gst_structure_get_int(structure, "width", &width);
            gst_structure_get_int(structure, "height", &height);

            // Важно: формат должен соответствовать настройкам пайплайна (RGB)
            QImage image((const uchar *)map.data, width, height, QImage::Format_RGB888);
            window->updateFrame(image);

            gst_buffer_unmap(buffer, &map);
        }
        gst_sample_unref(sample);
    }

    return GST_FLOW_OK;
}

// ===== КОНСТРУКТОР/ДЕСТРУКТОР =====
GStreamerClient::GStreamerClient(MainWindow *window)
{
    this->m_window = window;
}

GStreamerClient::~GStreamerClient()
{
}

// ===== ОСНОВНАЯ ФУНКЦИЯ ПРИЁМА И ЗАПИСИ =====
int GStreamerClient::listen()
{
    GstBus *bus;
    GstMessage *msg;
    GstStateChangeReturn ret;

    /* Initialize GStreamer */
    gst_init(0, 0);

    /* Create the elements */
    GstElement *pipeline = gst_pipeline_new("client_pipeline");
    GstElement *udpsrc = gst_element_factory_make("udpsrc", "source");
    GstElement *rtph264depay = gst_element_factory_make("rtph264depay", "depay");
    GstElement *h264parse = gst_element_factory_make("h264parse", "parse");
    GstElement *avdec_h264 = gst_element_factory_make("avdec_h264", "decoder");
    GstElement *videoconvert = gst_element_factory_make("videoconvert", "convert");
    GstElement *appsink = gst_element_factory_make("appsink", "appsink");

    // Элементы для записи (логирования) - только когда есть поток
    GstElement *tee = gst_element_factory_make("tee", "tee");
    GstElement *record_queue = gst_element_factory_make("queue", "record_queue");
    GstElement *stream_queue = gst_element_factory_make("queue", "stream_queue");
    GstElement *mp4mux = gst_element_factory_make("mp4mux", "mp4mux");
    GstElement *filesink = gst_element_factory_make("filesink", "filesink");

    if (!pipeline || !udpsrc || !rtph264depay || !h264parse || !avdec_h264 ||
        !videoconvert || !appsink || !tee || !record_queue || !stream_queue ||
        !mp4mux || !filesink)
    {
        g_printerr("Not all elements could be created.\n");
        return -1;
    }

    // Настройка источника - используем более гибкие caps
    // Важно: пробелы после запятых в caps строке могут вызывать проблемы на некоторых системах
    GstCaps *src_caps = gst_caps_new_simple("application/x-rtp",
                                            "media", G_TYPE_STRING, "video",
                                            "clock-rate", G_TYPE_INT, 90000,
                                            "encoding-name", G_TYPE_STRING, "H264",
                                            "payload", G_TYPE_INT, 96,
                                            NULL);
    g_object_set(udpsrc,
                 "port", PORT_CLIENT,
                 "buffer-size", 2097152,
                 "caps", src_caps,
                 "timeout", (guint64)0,  // Не устанавливать таймаут - ждать бесконечно
                 NULL);
    gst_caps_unref(src_caps);

    // Настройка декодера
    g_object_set(avdec_h264,
                 "max-threads", 4,
                 "skip-frame", 0,
                 "output-corrupt", FALSE,
                 NULL);

    // Настройка appsink для отображения
    g_object_set(appsink,
                 "emit-signals", TRUE,
                 "sync", FALSE,
                 "max-lateness", -1,
                 "max-buffers", 5,
                 "drop", FALSE,
                 NULL);

    GstCaps *caps = gst_caps_from_string("video/x-raw,format=RGB");
    g_object_set(appsink, "caps", caps, NULL);
    gst_caps_unref(caps);

    // Настройка записи: сохраняем в файл без перекодирования
    g_object_set(filesink,
                 "location", "client_recording.mp4",
                 "sync", FALSE,
                 NULL);
    
    // Важно: mp4mux должен быть в режиме stream для работы с live-потоком
    g_object_set(mp4mux,
                 "streamable", TRUE,
                 "faststart", TRUE,
                 NULL);

    // Добавляем ВСЕ элементы в пайплайн
    gst_bin_add_many(GST_BIN(pipeline),
                     udpsrc, rtph264depay, h264parse, tee,
                     stream_queue, avdec_h264, videoconvert, appsink,
                     record_queue, mp4mux, filesink,
                     NULL);

    // 1. Связываем основную цепочку до tee
    if (!gst_element_link_many(udpsrc, rtph264depay, h264parse, tee, NULL))
    {
        g_printerr("Failed to link source -> tee chain.\n");
        gst_object_unref(pipeline);
        return -1;
    }

    // 2. Ветка отображения: tee → queue → decoder → convert → appsink
    GstPad *tee_src_pad_display = gst_element_request_pad_simple(tee, "src_%u");
    GstPad *stream_queue_sink = gst_element_get_static_pad(stream_queue, "sink");
    if (!tee_src_pad_display || !stream_queue_sink ||
        gst_pad_link(tee_src_pad_display, stream_queue_sink) != GST_PAD_LINK_OK)
    {
        g_printerr("Failed to link tee to display branch.\n");
        gst_object_unref(pipeline);
        return -1;
    }
    gst_object_unref(tee_src_pad_display);
    gst_object_unref(stream_queue_sink);

    if (!gst_element_link_many(stream_queue, avdec_h264, videoconvert, appsink, NULL))
    {
        g_printerr("Failed to link display branch.\n");
        gst_object_unref(pipeline);
        return -1;
    }

    // 3. Ветка записи: tee → queue → mp4mux → filesink
    GstPad *tee_src_pad_record = gst_element_request_pad_simple(tee, "src_%u");
    GstPad *record_queue_sink = gst_element_get_static_pad(record_queue, "sink");
    if (!tee_src_pad_record || !record_queue_sink ||
        gst_pad_link(tee_src_pad_record, record_queue_sink) != GST_PAD_LINK_OK)
    {
        g_printerr("Failed to link tee to recording branch.\n");
        gst_object_unref(pipeline);
        return -1;
    }
    gst_object_unref(tee_src_pad_record);
    gst_object_unref(record_queue_sink);

    if (!gst_element_link_many(record_queue, mp4mux, filesink, NULL))
    {
        g_printerr("Failed to link recording branch.\n");
        gst_object_unref(pipeline);
        return -1;
    }

    // Подключаем обработчик кадров для отображения
    g_signal_connect(appsink, "new-sample", G_CALLBACK(on_new_sample_callback), this->m_window);

    GMainLoop *main_loop = g_main_loop_new(NULL, FALSE);

    BusData *bus_data = g_new0(BusData, 1); // Используем g_new0 вместо g_new
    bus_data->pipeline = pipeline;
    bus_data->main_loop = main_loop;

    /* Запуск пайплайнов */
    // Сначала переводим в PAUSED для преролла, затем в PLAYING
    ret = gst_element_set_state(pipeline, GST_STATE_PAUSED);
    if (ret == GST_STATE_CHANGE_FAILURE)
    {
        g_printerr("Unable to set pipeline to PAUSED.\n");
        gst_object_unref(pipeline);
        g_free(bus_data);
        return -1;
    }
    
    // Ждем немного для инициализации сети
    g_usleep(100000); // 100ms
    
    ret = gst_element_set_state(pipeline, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE)
    {
        g_printerr("Unable to set pipeline to PLAYING.\n");
        gst_object_unref(pipeline);
        g_free(bus_data);
        return -1;
    }

    g_print("Client pipeline started. Recording to 'client_recording.mp4'...\n");
    g_print("Waiting for video stream on port %d...\n", PORT_CLIENT);
    g_print("Note: Pipeline will wait for incoming RTP packets.\n");

    /* Ожидание событий */
    bus = gst_element_get_bus(pipeline);

    gst_bus_add_watch(bus, bus_msg_handler, bus_data);

    g_main_loop_run(main_loop);

    /* Очистка ресурсов */
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    g_main_loop_unref(main_loop);
    g_free(bus_data);

    g_print("Recording saved to 'client_recording.mp4'\n");
    return 0;
}

int GStreamerClient::run_listen()
{
#if defined(__APPLE__) && TARGET_OS_MAC && !TARGET_OS_IPHONE
    return gst_macos_main((GstMainFunc)this->listen, NULL);
#else
    return this->listen();
#endif
}