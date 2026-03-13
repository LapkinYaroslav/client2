#include "keyboard_handler.h"
#include <QKeyEvent>
#include <QCoreApplication>
#include <QDebug>
#include <QDateTime>

KeyboardHandler::KeyboardHandler(QObject *parent)
    : QObject(parent)
{
    // === command.txt - только последняя команда ===
    m_commandFile.setFileName("command.txt");
    if (!m_commandFile.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qWarning() << "Не удалось открыть command.txt для записи";
    }
    m_commandStream.setDevice(&m_commandFile);

    // === history.txt - вся история команд ===
    m_logFile.setFileName("history.txt");
    if (!m_logFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Append))
    {
        qWarning() << "Не удалось открыть history.txt для записи";
    }
    m_logStream.setDevice(&m_logFile);

    // Маппинг клавиш
    m_keyMap[Qt::Key_W] = "Forward";
    m_keyMap[Qt::Key_S] = "Back";
    m_keyMap[Qt::Key_A] = "Left";
    m_keyMap[Qt::Key_D] = "Right";
    m_keyMap[Qt::Key_Q] = "Quit";
}

KeyboardHandler::~KeyboardHandler()
{
    if (m_commandFile.isOpen())
    {
        m_commandFile.close();
    }
    if (m_logFile.isOpen())
    {
        m_logFile.close();
    }
}

bool KeyboardHandler::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);

        if (m_keyMap.contains(keyEvent->key()))
        {
            QString command = m_keyMap[keyEvent->key()];
            writeCommand(command);
            emit commandReceived(command);

            // // Если нажали Q - закрываем приложение
            // if (command == "Quit")
            // {
            //     QCoreApplication::quit();
            // }

            return true; // событие обработано
        }
    }

    return QObject::eventFilter(obj, event);
}

void KeyboardHandler::writeCommand(const QString &command)
{
    // === Запись в command.txt (только последняя команда) ===
    if (m_commandFile.isOpen())
    {
        m_commandFile.resize(0); // Очищаем файл перед записью
        m_commandStream << command << "\n";
        m_commandStream.flush();
    }

    // === Запись в history.txt (вся история с временем) ===
    if (m_logFile.isOpen())
    {
        QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
        m_logStream << QString("[%1] %2\n").arg(timestamp, command);
        m_logStream.flush();
    }

    qDebug() << "Command:" << command;
}