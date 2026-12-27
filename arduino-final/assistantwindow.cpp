#include "assistantwindow.h"

#include "ollamaclient.h"

#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

AssistantWindow::AssistantWindow(QWidget *parent)
    : QWidget(parent),
      client(new OllamaClient(this)),
      conversationView(new QTextEdit(this)),
      messageInput(new QLineEdit(this)),
      sendButton(new QPushButton(tr("Envoyer"), this)),
      busyIndicator(new QLabel(tr("L'assistant prépare sa réponse…"), this))
{
    client->setToolExecutor([this](const QString &operation, const QJsonObject &arguments) {
        return repository.execute(operation, arguments);
    });

    auto *pageLayout = new QVBoxLayout(this);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(0);

    auto *header = new QFrame(this);
    header->setObjectName(QStringLiteral("assistantHeader"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(28, 18, 28, 18);
    headerLayout->setSpacing(4);
    auto *title = new QLabel(tr("Assistant SmartWeather"), header);
    title->setObjectName(QStringLiteral("assistantTitle"));
    auto *subtitle = new QLabel(tr("Posez vos questions à l'assistant local SmartWeather"), header);
    subtitle->setObjectName(QStringLiteral("assistantSubtitle"));
    auto *headerText = new QVBoxLayout;
    headerText->setSpacing(4);
    headerText->addWidget(title);
    headerText->addWidget(subtitle);
    auto *closeButton = new QPushButton(QStringLiteral("×"), header);
    closeButton->setObjectName(QStringLiteral("assistantCloseButton"));
    closeButton->setFixedSize(32, 32);
    closeButton->setCursor(Qt::PointingHandCursor);
    headerLayout->addLayout(headerText, 1);
    headerLayout->addWidget(closeButton, 0, Qt::AlignTop);
    pageLayout->addWidget(header);

    auto *body = new QWidget(this);
    body->setObjectName(QStringLiteral("assistantBody"));
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(24, 20, 24, 24);
    layout->setSpacing(12);

    auto *chatCard = new QFrame(body);
    chatCard->setObjectName(QStringLiteral("chatCard"));
    auto *chatLayout = new QVBoxLayout(chatCard);
    chatLayout->setContentsMargins(16, 16, 16, 16);
    chatLayout->setSpacing(12);
    auto *chatTitle = new QLabel(tr("Conversation"), chatCard);
    chatTitle->setObjectName(QStringLiteral("chatTitle"));
    chatLayout->addWidget(chatTitle);

    conversationView->setReadOnly(true);
    conversationView->setObjectName(QStringLiteral("conversationView"));
    conversationView->setPlaceholderText(tr("Les réponses de qwen3:4b apparaîtront ici."));
    chatLayout->addWidget(conversationView, 1);
    busyIndicator->setObjectName(QStringLiteral("assistantBusyIndicator"));
    busyIndicator->setStyleSheet(QStringLiteral("color:#64748B; font-size:12px;"));
    busyIndicator->hide();
    chatLayout->addWidget(busyIndicator);

    auto *inputLayout = new QHBoxLayout;
    inputLayout->setSpacing(10);
    messageInput->setPlaceholderText(tr("Saisissez votre question…"));
    messageInput->setObjectName(QStringLiteral("messageInput"));
    sendButton->setObjectName(QStringLiteral("sendButton"));
    inputLayout->addWidget(messageInput, 1);
    inputLayout->addWidget(sendButton);
    chatLayout->addLayout(inputLayout);
    layout->addWidget(chatCard, 1);
    pageLayout->addWidget(body, 1);

    setStyleSheet(QStringLiteral(R"(
    QWidget#assistantBody { background: #F4F7FB; }
        QFrame#assistantHeader { background: #287ACB; }
        QLabel#assistantTitle { color: white; font-size: 24px; font-weight: bold; }
        QLabel#assistantSubtitle { color: #E5F1FF; font-size: 12px; }
        QPushButton#assistantCloseButton { background:rgba(255,255,255,0.16); color:white; border:0; border-radius:16px; font-size:22px; }
        QPushButton#assistantCloseButton:hover { background:rgba(255,255,255,0.3); }
        QFrame#chatCard { background: white; border: 1px solid #D5E1EF; border-radius: 9px; }
        QLabel#chatTitle { color: #173B6C; font-size: 15px; font-weight: bold; }
        QTextEdit#conversationView {
            background: #F8FAFD; border: 1px solid #E0E7EF; border-radius: 7px;
            padding: 12px; color: #173B6C; selection-background-color: #DCEEFF;
        }
        QLineEdit#messageInput {
            background: white; border: 1px solid #C9D8E9; border-radius: 6px;
            padding: 9px 11px; min-height: 20px; color: #173B6C;
        }
        QLineEdit#messageInput:focus { border: 2px solid #287ACB; }
        QPushButton#sendButton {
            background: #246FD0; color: white; border: none; border-radius: 6px;
            padding: 9px 18px; min-height: 20px; font-weight: bold;
        }
        QPushButton#sendButton:hover { background: #195FB9; }
        QPushButton#sendButton:disabled { background: #94A3B8; }
    )"));

    connect(sendButton, &QPushButton::clicked, this, &AssistantWindow::sendCurrentMessage);
    connect(closeButton, &QPushButton::clicked, this, &AssistantWindow::closeRequested);
    connect(messageInput, &QLineEdit::returnPressed, this, &AssistantWindow::sendCurrentMessage);
    connect(client, &OllamaClient::requestStarted, this, [this]() {
        sendButton->setEnabled(false);
        messageInput->setEnabled(false);
        busyIndicator->show();
    });
    connect(client, &OllamaClient::responseReceived, this, [this](const QString &response) {
        appendMessage(tr("Assistant"), response);
        sendButton->setEnabled(true);
        messageInput->setEnabled(true);
        busyIndicator->hide();
        messageInput->setFocus();
    });
    connect(client, &OllamaClient::errorOccurred, this, [this](const QString &error) {
        appendMessage(tr("Erreur"), error);
        sendButton->setEnabled(true);
        messageInput->setEnabled(true);
        busyIndicator->hide();
        messageInput->setFocus();
    });

    messageInput->setText(QStringLiteral("Bonjour ! Présente-toi comme l'assistant intelligent de SmartWeather."));
    appendMessage(tr("Système"), tr("Assistant prêt : réponses générées localement par qwen3:4b, avec lectures Oracle en consultation uniquement."));
}

void AssistantWindow::sendCurrentMessage()
{
    const QString message = messageInput->text().trimmed();
    if (message.isEmpty())
        return;

    appendMessage(tr("Vous"), message);
    messageInput->clear();
    client->sendMessage(message);
}

void AssistantWindow::setCurrentInterface(const QString &interfaceName)
{
    client->setCurrentInterface(interfaceName);
}

void AssistantWindow::appendMessage(const QString &speaker, const QString &message)
{
    QString color = QStringLiteral("#173B6C");
    if (speaker == tr("Vous"))
        color = QStringLiteral("#246FD0");
    else if (speaker == tr("Erreur"))
        color = QStringLiteral("#DC2626");
    else if (speaker == tr("Système"))
        color = QStringLiteral("#64748B");

    conversationView->append(QStringLiteral(
        "<p style='margin: 8px 0; color:%1;'><b>%2 :</b><br>%3</p>")
                                 .arg(color, speaker.toHtmlEscaped(), message.toHtmlEscaped()));
}
