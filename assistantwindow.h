#ifndef ASSISTANTWINDOW_H
#define ASSISTANTWINDOW_H

#include <QWidget>
#include <QString>
#include "oraclereadrepository.h"

class OllamaClient;
class QLineEdit;
class QPushButton;
class QTextEdit;
class QLabel;

class AssistantWindow : public QWidget
{
    Q_OBJECT

public:
    explicit AssistantWindow(QWidget *parent = nullptr);
    void setCurrentInterface(const QString &interfaceName);

signals:
    void closeRequested();

private slots:
    void sendCurrentMessage();

private:
    OllamaClient *client;
    OracleReadRepository repository;
    QTextEdit *conversationView;
    QLineEdit *messageInput;
    QPushButton *sendButton;
    QLabel *busyIndicator;

    void appendMessage(const QString &speaker, const QString &message);
};

#endif // ASSISTANTWINDOW_H
