#ifndef OLLAMACLIENT_H
#define OLLAMACLIENT_H

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

// Asynchronous client for the local Ollama /api/chat endpoint.
class OllamaClient : public QObject
{
    Q_OBJECT

public:
    explicit OllamaClient(QObject *parent = nullptr);

    void sendMessage(const QString &message);
    void clearConversation();
    void setEndpoint(const QUrl &endpoint);
    void setModel(const QString &model);
    void setCurrentInterface(const QString &interfaceName);
    void setToolExecutor(const std::function<QJsonObject(const QString &, const QJsonObject &)> &executor);

signals:
    void responseReceived(const QString &response);
    void errorOccurred(const QString &message);
    void requestStarted();

private:
    QNetworkAccessManager *networkManager;
    QUrl endpoint;
    QString model;
    QJsonArray messages;
    bool requestInProgress;
    int toolCallsThisTurn;
    QString currentInterface;
    std::function<QJsonObject(const QString &, const QJsonObject &)> toolExecutor;

    void handleReply(QNetworkReply *reply);
    void postChatRequest(int turnStartIndex);
    void rollbackTurn(int turnStartIndex);
};

#endif // OLLAMACLIENT_H
