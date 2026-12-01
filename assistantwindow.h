#ifndef ASSISTANTWINDOW_H
#define ASSISTANTWINDOW_H

#include <QWidget>
#include "oraclereadrepository.h"

class OllamaClient;
class QLineEdit;
class QPushButton;
class QTextEdit;

class AssistantWindow : public QWidget
{
    Q_OBJECT

public:
    explicit AssistantWindow(QWidget *parent = nullptr);

private slots:
    void sendCurrentMessage();

private:
    OllamaClient *client;
    OracleReadRepository repository;
    QTextEdit *conversationView;
    QLineEdit *messageInput;
    QPushButton *sendButton;

    void appendMessage(const QString &speaker, const QString &message);
};

#endif // ASSISTANTWINDOW_H
