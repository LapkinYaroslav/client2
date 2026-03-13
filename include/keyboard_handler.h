#ifndef KEYBOARD_HANDLER_H
#define KEYBOARD_HANDLER_H

#include <QObject>
#include <QFile>
#include <QTextStream>
#include <QMap>

class KeyboardHandler : public QObject
{
    Q_OBJECT

public:
    explicit KeyboardHandler(QObject *parent = nullptr);
    ~KeyboardHandler();

    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void commandReceived(const QString &command);

private:
    QFile m_commandFile; // command.txt - только последняя команда
    QFile m_logFile;     // history.txt - вся история команд
    QTextStream m_commandStream;
    QTextStream m_logStream;
    QMap<int, QString> m_keyMap;

    void writeCommand(const QString &command);
};

#endif // KEYBOARD_HANDLER_H