#include <QMainWindow>
#include <QWidget>
#include <QImage>
#include <QDebug>

#include "keyboard_handler.h"
#include "main_window.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    m_videoWidget = new VideoWidget(this);
    setCentralWidget(m_videoWidget);
    showMaximized();

    // Создаём и подключаем обработчик клавиатуры
    m_keyboardHandler = new KeyboardHandler(this);
    this->installEventFilter(m_keyboardHandler);

    connect(m_keyboardHandler, &KeyboardHandler::commandReceived,
            this, [](const QString &command)
            { qDebug() << "Received command:" << command; });
}

void MainWindow::updateFrame(const QImage &frame)
{
    // m_videoWidget->updateFrame(frame);
    QMetaObject::invokeMethod(this->m_videoWidget, "updateFrame", Qt::QueuedConnection, Q_ARG(QImage, frame));
}