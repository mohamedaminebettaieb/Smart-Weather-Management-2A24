#ifndef ASSISTANTWINDOW_H
#define ASSISTANTWINDOW_H

#include <QWidget>
#include <QString>
#include "oraclereadrepository.h"

class OllamaClient;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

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
    QScrollArea *conversationView;
    QVBoxLayout *messagesLayout;
    QLineEdit *messageInput;
    QPushButton *sendButton;
    QWidget *busyIndicator;

    void appendMessage(const QString &speaker, const QString &message);
    void setBusy(bool busy);
};

#endif // ASSISTANTWINDOW_H
