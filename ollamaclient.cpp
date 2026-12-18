#include "ollamaclient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace {
QJsonObject makeFunctionTool(const QString &name, const QString &description,
                             const QJsonObject &properties, const QJsonArray &required = {})
{
    QJsonObject parameters;
    parameters.insert(QStringLiteral("type"), QStringLiteral("object"));
    parameters.insert(QStringLiteral("properties"), properties);
    if (!required.isEmpty())
        parameters.insert(QStringLiteral("required"), required);

    QJsonObject function;
    function.insert(QStringLiteral("name"), name);
    function.insert(QStringLiteral("description"), description);
    function.insert(QStringLiteral("parameters"), parameters);

    QJsonObject tool;
    tool.insert(QStringLiteral("type"), QStringLiteral("function"));
    tool.insert(QStringLiteral("function"), function);
    return tool;
}

QJsonObject systemMessage(const QString &currentInterface = QString())
{
    QString instructions = QStringLiteral(
                 "You are SmartWeather's read-only data assistant. Answer in the user's language, French or English. "
                 "For every question asking about database records, fields, relationships, or statistics, call the relevant Oracle read tools first. "
                 "For questions spanning modules, call every relevant tool. Never guess records, schema, relationships, or counts. "
                 "Use only tool results as evidence. If a tool reports unavailable data, state clearly that the information is unavailable. "
                 "If a successful read returns an empty records array, state that no matching records were found; do not infer or create records. "
                 "If the tool result is limited, say that the displayed records are limited. Never claim to have changed the database. "
                 "You cannot execute SQL; the tools only retrieve information.");
    if (!currentInterface.trimmed().isEmpty())
        instructions += QStringLiteral(" The user is currently viewing the %1 interface; use this as context when relevant, while still answering general SmartWeather questions.").arg(currentInterface);
    return {{QStringLiteral("role"), QStringLiteral("system")},
            {QStringLiteral("content"), instructions}};
}

QJsonArray ollamaTools()
{
    QJsonArray tools;
    QJsonObject searchProperties{{QStringLiteral("search"), QJsonObject{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("description"), QStringLiteral("Optional name, location, ID, status, or type to search for. A short value or phrase is accepted; the C++ reader extracts meaningful terms safely.")}}}};
    tools.append(makeFunctionTool(QStringLiteral("read_stations"), QStringLiteral("Read real stations and their linked bureau information from Oracle."), searchProperties));
    tools.append(makeFunctionTool(QStringLiteral("read_bureaux"), QStringLiteral("Read real bureaux from Oracle."), searchProperties));
    tools.append(makeFunctionTool(QStringLiteral("read_technicians"), QStringLiteral("Read real technicians from Oracle."), searchProperties));
    tools.append(makeFunctionTool(QStringLiteral("read_equipments"), QStringLiteral("Read real equipment and its linked station from Oracle."), searchProperties));
    tools.append(makeFunctionTool(QStringLiteral("read_technician_equipment"), QStringLiteral("Read real technician-to-equipment assignments from MAINTENIR, only if Oracle confirms its columns."), searchProperties));

    QJsonObject moduleProperties{{QStringLiteral("module"), QJsonObject{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("enum"), QJsonArray{QStringLiteral("stations"), QStringLiteral("bureaux"),
                                             QStringLiteral("techniciens"), QStringLiteral("equipements")}}}}};
    tools.append(makeFunctionTool(QStringLiteral("summarize_records"),
                                  QStringLiteral("Get an exact total and counts by status for one management module."),
                                  moduleProperties, QJsonArray{QStringLiteral("module")}));
    return tools;
}
}

OllamaClient::OllamaClient(QObject *parent)
    : QObject(parent),
      networkManager(new QNetworkAccessManager(this)),
      endpoint(QStringLiteral("http://localhost:11434/api/chat")),
      model(QStringLiteral("qwen3:4b")),
      requestInProgress(false),
      toolCallsThisTurn(0)
{
    messages.append(::systemMessage());

    connect(networkManager, &QNetworkAccessManager::finished,
            this, &OllamaClient::handleReply);
}

void OllamaClient::sendMessage(const QString &message)
{
    const QString trimmedMessage = message.trimmed();
    if (trimmedMessage.isEmpty()) {
        emit errorOccurred(tr("Veuillez saisir un message."));
        return;
    }
    if (requestInProgress) {
        emit errorOccurred(tr("Une requête Ollama est déjà en cours."));
        return;
    }

    QJsonObject userMessage;
    userMessage.insert(QStringLiteral("role"), QStringLiteral("user"));
    userMessage.insert(QStringLiteral("content"), trimmedMessage);
    messages.append(userMessage);

    const int turnStartIndex = messages.size() - 1;
    toolCallsThisTurn = 0;
    requestInProgress = true;
    emit requestStarted();
    postChatRequest(turnStartIndex);
}

void OllamaClient::handleReply(QNetworkReply *reply)
{
    const QByteArray data = reply->readAll();
    const QNetworkReply::NetworkError networkError = reply->error();
    const QString networkErrorText = reply->errorString();
    const int turnStartIndex = reply->property("turnStartIndex").toInt();
    reply->deleteLater();

    if (networkError != QNetworkReply::NoError) {
        rollbackTurn(turnStartIndex);
        requestInProgress = false;
        emit errorOccurred(tr("Impossible de joindre Ollama (%1). Vérifiez que le service local est démarré sur http://localhost:11434 et que le modèle %2 est disponible.")
                               .arg(networkErrorText, model));
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        rollbackTurn(turnStartIndex);
        requestInProgress = false;
        emit errorOccurred(tr("Ollama a renvoyé une réponse JSON invalide."));
        return;
    }

    const QJsonObject root = document.object();
    const QJsonObject responseMessage = root.value(QStringLiteral("message")).toObject();
    const QString response = responseMessage.value(QStringLiteral("content")).toString();
    const QJsonArray toolCalls = responseMessage.value(QStringLiteral("tool_calls")).toArray();
    if (!toolCalls.isEmpty()) {
        if (toolCallsThisTurn + toolCalls.size() > 8) {
            rollbackTurn(turnStartIndex);
            requestInProgress = false;
            emit errorOccurred(tr("L'assistant a dépassé la limite de lectures autorisées pour cette question."));
            return;
        }

        messages.append(responseMessage);
        for (const QJsonValue &toolCallValue : toolCalls) {
            const QJsonObject function = toolCallValue.toObject()
                                             .value(QStringLiteral("function")).toObject();
            const QString name = function.value(QStringLiteral("name")).toString();
            const QJsonObject arguments = function.value(QStringLiteral("arguments")).toObject();
            QJsonObject result;
            if (toolExecutor && !name.isEmpty())
                result = toolExecutor(name, arguments);
            else
                result = {{QStringLiteral("available"), false},
                          {QStringLiteral("reason"), QStringLiteral("La lecture Oracle n'est pas configurée.")}};

            QJsonObject toolMessage;
            toolMessage.insert(QStringLiteral("role"), QStringLiteral("tool"));
            toolMessage.insert(QStringLiteral("tool_name"), name);
            toolMessage.insert(QStringLiteral("content"),
                               QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)));
            messages.append(toolMessage);
            ++toolCallsThisTurn;
        }
        postChatRequest(turnStartIndex);
        return;
    }

    if (toolCallsThisTurn == 0) {
        rollbackTurn(turnStartIndex);
        requestInProgress = false;
        emit responseReceived(tr("Je ne peux répondre qu’à partir d’informations vérifiées par les fonctions de lecture Oracle. Aucune donnée n’a été récupérée pour cette question."));
        return;
    }

    if (responseMessage.value(QStringLiteral("role")).toString() != QStringLiteral("assistant")
        || response.isEmpty()) {
        rollbackTurn(turnStartIndex);
        requestInProgress = false;
        emit errorOccurred(tr("La réponse Ollama ne contient pas de message assistant valide."));
        return;
    }

    messages.append(responseMessage);
    requestInProgress = false;
    emit responseReceived(response.trimmed());
}

void OllamaClient::postChatRequest(int turnStartIndex)
{
    QJsonObject body;
    body.insert(QStringLiteral("model"), model);
    body.insert(QStringLiteral("messages"), messages);
    body.insert(QStringLiteral("tools"), ollamaTools());
    body.insert(QStringLiteral("stream"), false);

    QNetworkRequest request(endpoint);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setTransferTimeout(120000);
    QNetworkReply *reply = networkManager->post(
        request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    reply->setProperty("turnStartIndex", turnStartIndex);
}

void OllamaClient::rollbackTurn(int turnStartIndex)
{
    if (turnStartIndex < 1 || turnStartIndex >= messages.size())
        return;
    while (messages.size() > turnStartIndex)
        messages.removeLast();
}

void OllamaClient::clearConversation()
{
    if (!requestInProgress) {
        messages = QJsonArray();
        messages.append(::systemMessage());
    }
}

void OllamaClient::setEndpoint(const QUrl &newEndpoint)
{
    if (newEndpoint.isValid() && !newEndpoint.isEmpty())
        endpoint = newEndpoint;
}

void OllamaClient::setModel(const QString &newModel)
{
    if (!newModel.trimmed().isEmpty())
        model = newModel.trimmed();
}

void OllamaClient::setCurrentInterface(const QString &interfaceName)
{
    currentInterface = interfaceName.trimmed();
    if (!messages.isEmpty())
        messages[0] = ::systemMessage(currentInterface);
}

void OllamaClient::setToolExecutor(
    const std::function<QJsonObject(const QString &, const QJsonObject &)> &executor)
{
    toolExecutor = executor;
}
