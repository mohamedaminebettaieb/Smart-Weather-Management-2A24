#include "assistantwindow.h"

#include "identite.h"
#include "ollamaclient.h"

#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace
{
// Trois points animes pendant que Nimbus reflechit
class Points : public QWidget
{
public:
    explicit Points(QWidget *parent) : QWidget(parent)
    {
        setFixedSize(86, 36);
        auto *t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this]() {
            if (isVisible())
            {
                m_phase += 0.45;
                update();
            }
        });
        t->start(90);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 30));
        p.drawRoundedRect(rect(), 16, 16);
        p.setBrush(QColor("#2BD4D9"));
        for (int i = 0; i < 3; ++i)
            p.drawEllipse(QPointF(24 + i * 19, 18 - 4 * std::max(0.0, std::sin(m_phase - i))), 4.5, 4.5);
    }

private:
    double m_phase = 0;
};
}

AssistantWindow::AssistantWindow(QWidget *parent)
    : QWidget(parent),
      client(new OllamaClient(this)),
      conversationView(new QScrollArea(this)),
      messagesLayout(nullptr),
      messageInput(new QLineEdit(this)),
      sendButton(new QPushButton(QStringLiteral("➤"), this)),
      busyIndicator(nullptr)
{
    client->setToolExecutor([this](const QString &operation, const QJsonObject &arguments) {
        return repository.execute(operation, arguments);
    });
    setObjectName(QStringLiteral("nimbus"));
    setAttribute(Qt::WA_StyledBackground);

    auto *page = new QVBoxLayout(this);
    page->setContentsMargins(18, 16, 18, 16);
    page->setSpacing(12);

    auto *header = new QHBoxLayout;
    header->setSpacing(10);
    auto *avatar = new QLabel(this);
    avatar->setPixmap(Identite::logo(46));
    avatar->setFixedSize(46, 46);
    auto *names = new QVBoxLayout;
    names->setSpacing(0);
    auto *title = new QLabel(QStringLiteral("Nimbus"), this);
    title->setObjectName(QStringLiteral("assistantTitle"));
    auto *subtitle = new QLabel(tr("Assistant SmartWeather · IA locale"), this);
    subtitle->setObjectName(QStringLiteral("assistantSubtitle"));
    names->addWidget(title);
    names->addWidget(subtitle);
    auto *closeButton = new QPushButton(QStringLiteral("—"), this);
    closeButton->setObjectName(QStringLiteral("assistantCloseButton"));
    closeButton->setToolTip(tr("Réduire"));
    closeButton->setFixedSize(32, 32);
    closeButton->setCursor(Qt::PointingHandCursor);
    header->addWidget(avatar);
    header->addLayout(names, 1);
    header->addWidget(closeButton);
    page->addLayout(header);

    conversationView->setObjectName(QStringLiteral("conversationView"));
    conversationView->setWidgetResizable(true);
    conversationView->setFrameShape(QFrame::NoFrame);
    conversationView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("messages"));
    messagesLayout = new QVBoxLayout(content);
    messagesLayout->setContentsMargins(0, 4, 4, 4);
    messagesLayout->setSpacing(10);
    messagesLayout->addStretch();
    conversationView->setWidget(content);
    page->addWidget(conversationView, 1);

    // Fait defiler jusqu'au dernier message
    QScrollBar *bar = conversationView->verticalScrollBar();
    connect(bar, &QScrollBar::rangeChanged, bar, [bar](int, int max) { bar->setValue(max); });

    busyIndicator = new Points(this);
    busyIndicator->setObjectName(QStringLiteral("assistantBusyIndicator"));
    busyIndicator->hide();
    page->addWidget(busyIndicator);

    const QStringList suggestions = {
        tr("Bonjour ! Présente-toi comme l'assistant intelligent de SmartWeather."),
        tr("Quels équipements sont en maintenance ?"),
        tr("Donne-moi la liste des stations.")
    };
    const QStringList courts = { tr("Présente-toi"), tr("Équipements en maintenance"),
                                 tr("Liste des stations") };
    for (int i = 0; i < suggestions.size(); ++i)
    {
        auto *chip = new QPushButton(courts.at(i), this);
        chip->setObjectName(QStringLiteral("chip"));
        chip->setCursor(Qt::PointingHandCursor);
        const QString question = suggestions.at(i);
        connect(chip, &QPushButton::clicked, this, [this, question]() {
            if (!messageInput->isEnabled())
                return;
            messageInput->setText(question);
            sendCurrentMessage();
        });
        page->addWidget(chip, 0, Qt::AlignLeft);
    }

    auto *inputLayout = new QHBoxLayout;
    inputLayout->setSpacing(8);
    messageInput->setPlaceholderText(tr("Écrivez votre question…"));
    messageInput->setObjectName(QStringLiteral("messageInput"));
    sendButton->setObjectName(QStringLiteral("sendButton"));
    sendButton->setFixedSize(44, 44);
    sendButton->setCursor(Qt::PointingHandCursor);
    inputLayout->addWidget(messageInput, 1);
    inputLayout->addWidget(sendButton);
    page->addLayout(inputLayout);

    setStyleSheet(QStringLiteral(R"(
        QWidget#nimbus {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #141B38, stop:1 #2F3A6B);
            border-radius: 22px;
        }
        QLabel { background: transparent; }
        QLabel#assistantTitle { color: white; font-size: 21px; font-weight: bold; }
        QLabel#assistantSubtitle { color: #B9C4E8; font-size: 11px; }
        QScrollArea#conversationView, QWidget#messages { background: transparent; }
        QLabel#bulleAssistant { background: #2A335C; color: white; border-radius: 16px; padding: 10px 13px; }
        QLabel#bulleVous { background: #2478B8; color: white; border-radius: 16px; padding: 10px 13px; }
        QLabel#bulleErreur { background: #5A2A3A; color: #FFD9D9; border-radius: 16px; padding: 10px 13px; }
        QLabel#bulleSysteme { color: #8E9AC8; font-size: 11px; padding: 2px; }
        QPushButton#assistantCloseButton { background: #2A335C; color: white; border: 0; border-radius: 16px; }
        QPushButton#assistantCloseButton:hover { background: #3A4680; }
        QPushButton#chip { color: #DCE4FF; border: 1px solid #56628F; border-radius: 14px;
            background: transparent; padding: 6px 14px; font-size: 12px; }
        QPushButton#chip:hover { background: #3A4680; }
        QLineEdit#messageInput { background: white; border: 2px solid transparent; border-radius: 22px;
            padding: 0 14px; min-height: 40px; color: #1B2A41; }
        QLineEdit#messageInput:focus { border: 2px solid #2BD4D9; }
        QPushButton#sendButton { background: #2BD4D9; color: #141B38; border: none; border-radius: 22px; font-size: 18px; }
        QPushButton#sendButton:hover { background: #6FE5E8; }
        QPushButton#sendButton:disabled { background: #56628F; }
        QScrollBar:vertical { background: transparent; width: 8px; }
        QScrollBar::handle:vertical { background: #56628F; border-radius: 4px; min-height: 28px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
    )"));

    connect(sendButton, &QPushButton::clicked, this, &AssistantWindow::sendCurrentMessage);
    connect(closeButton, &QPushButton::clicked, this, &AssistantWindow::closeRequested);
    connect(messageInput, &QLineEdit::returnPressed, this, &AssistantWindow::sendCurrentMessage);
    connect(client, &OllamaClient::requestStarted, this, [this]() { setBusy(true); });
    connect(client, &OllamaClient::responseReceived, this, [this](const QString &response) {
        appendMessage(tr("Assistant"), response);
        setBusy(false);
    });
    connect(client, &OllamaClient::errorOccurred, this, [this](const QString &error) {
        appendMessage(tr("Erreur"), error);
        setBusy(false);
    });

    appendMessage(tr("Système"), tr("Réponses générées localement par qwen3:4b, lectures Oracle en consultation uniquement."));
    appendMessage(tr("Assistant"), tr("Bonjour ! Je suis Nimbus. Que voulez-vous savoir ?"));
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

void AssistantWindow::setBusy(bool busy)
{
    sendButton->setEnabled(!busy);
    messageInput->setEnabled(!busy);
    busyIndicator->setVisible(busy);
    if (!busy)
        messageInput->setFocus();
}

void AssistantWindow::appendMessage(const QString &speaker, const QString &message)
{
    const bool mine = speaker == tr("Vous");
    const bool system = speaker == tr("Système");

    auto *bubble = new QLabel;
    bubble->setTextFormat(Qt::PlainText);
    bubble->setText(message);
    bubble->setWordWrap(true);
    bubble->setTextInteractionFlags(Qt::TextSelectableByMouse);
    bubble->setObjectName(mine ? "bulleVous" : system ? "bulleSysteme"
                          : speaker == tr("Erreur") ? "bulleErreur" : "bulleAssistant");

    auto *line = new QWidget;
    auto *layout = new QHBoxLayout(line);
    layout->setContentsMargins(mine ? 45 : 0, 0, mine || system ? 0 : 25, 0);
    layout->addWidget(bubble, 1);
    messagesLayout->addWidget(line);

    // Apparition en fondu
    auto *opacity = new QGraphicsOpacityEffect(line);
    line->setGraphicsEffect(opacity);
    auto *fade = new QPropertyAnimation(opacity, "opacity", opacity);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setDuration(250);
    connect(fade, &QPropertyAnimation::finished, line, [line]() { line->setGraphicsEffect(nullptr); },
            Qt::QueuedConnection);
    fade->start();
}
