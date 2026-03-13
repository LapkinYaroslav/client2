#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QMainWindow>
#include <QWidget>
#include <QImage>

#include "video_widget.h"
#include "keyboard_handler.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    void updateFrame(const QImage &frame);

private:
    VideoWidget *m_videoWidget;
    KeyboardHandler *m_keyboardHandler;
};

#endif // MAIN_WINDOW_H