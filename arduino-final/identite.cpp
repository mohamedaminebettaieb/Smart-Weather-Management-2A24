#include "identite.h"

#include <QCheckBox>
#include <QDialog>
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace
{
// Fond de la page de connexion : la photo du ciel + une brume qui derive
class FondCiel : public QObject
{
public:
    explicit FondCiel(QWidget *page) : QObject(page), m_page(page), m_photo(":/ciel.jpg")
    {
        auto *t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this]() {
            if (m_page->isVisible())
            {
                m_phase += 0.004;
                m_page->update();
            }
        });
        t->start(60);
        page->installEventFilter(this);
    }

    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o != m_page || e->type() != QEvent::Paint)
            return QObject::eventFilter(o, e);

        QPainter p(m_page);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = m_page->rect();
        if (!m_photo.isNull())
        {
            if (m_cache.isNull() || m_taille != m_page->size())
            {
                m_taille = m_page->size();
                m_cache = m_photo.scaled(m_taille, Qt::KeepAspectRatioByExpanding,
                                         Qt::SmoothTransformation);
            }
            // Cale en bas pour garder la mer visible
            p.drawPixmap((m_taille.width() - m_cache.width()) / 2,
                         m_taille.height() - m_cache.height(), m_cache);
        }
        else
        {
            QLinearGradient g(r.topLeft(), r.bottomLeft());
            g.setColorAt(0, QColor("#C7E5F8"));
            g.setColorAt(0.55, QColor("#F6FBFD"));
            g.setColorAt(1, QColor("#8FBFDD"));
            p.fillRect(r, g);
        }
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 4; ++i)
        {
            const double x = std::fmod(m_phase * (0.5 + i * 0.2) + i * 0.29, 1.4) - 0.2;
            const QPointF c(x * r.width(), r.height() * (0.12 + i * 0.11));
            const double R = r.width() * (0.10 + i * 0.02);
            QRadialGradient g(c, R);
            g.setColorAt(0, QColor(255, 255, 255, 120));
            g.setColorAt(1, QColor(255, 255, 255, 0));
            p.setBrush(g);
            p.drawEllipse(c, R, R * 0.45);
        }
        return true;
    }

private:
    QWidget *m_page;
    QPixmap m_photo, m_cache;
    QSize m_taille;
    double m_phase = 0;
};
}

void Identite::dessinerLogo(QPainter &p, const QPointF &c, double R)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QLinearGradient g(c - QPointF(R, R), c + QPointF(R, R));
    g.setColorAt(0, QColor("#2BD4D9"));
    g.setColorAt(1, QColor("#6C63E8"));
    p.setBrush(g);
    p.drawEllipse(c, R, R);

    const double s = R / 105.0;
    QPainterPath n;
    n.setFillRule(Qt::WindingFill);
    n.addEllipse(c + QPointF(-34 * s, 6 * s), 30 * s, 24 * s);
    n.addEllipse(c + QPointF(4 * s, -12 * s), 40 * s, 36 * s);
    n.addEllipse(c + QPointF(42 * s, 8 * s), 30 * s, 22 * s);
    n.addRoundedRect(QRectF(c.x() - 62 * s, c.y() + 2 * s, 132 * s, 30 * s), 15 * s, 15 * s);
    p.setBrush(Qt::white);
    p.drawPath(n.simplified());

    const QPointF e = c + QPointF(R * 0.55, -R * 0.55);
    const double a = R * 0.3;
    QPainterPath etoile;
    etoile.moveTo(e + QPointF(0, -a));
    etoile.quadTo(e, e + QPointF(a, 0));
    etoile.quadTo(e, e + QPointF(0, a));
    etoile.quadTo(e, e + QPointF(-a, 0));
    etoile.quadTo(e, e + QPointF(0, -a));
    p.setBrush(QColor("#FFD36E"));
    p.drawPath(etoile);
    p.restore();
}

QPixmap Identite::logo(int taille)
{
    QPixmap pm(taille * 2, taille * 2);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    dessinerLogo(p, QPointF(taille / 2.0, taille / 2.0), taille / 2.0 - 1);
    return pm;
}

void Identite::habillerConnexion(QWidget *fenetre)
{
    auto *page = fenetre->findChild<QFrame *>("pageLogin");
    auto *carte = fenetre->findChild<QFrame *>("carteLogin");
    if (!page || !carte)
        return;

    delete page->layout();
    auto *ligne = new QHBoxLayout(page);
    ligne->setContentsMargins(80, 40, 100, 40);
    ligne->setSpacing(40);

    auto *marque = new QVBoxLayout;
    marque->setSpacing(18);
    auto *entete = new QHBoxLayout;
    entete->setSpacing(14);
    auto *image = new QLabel(page);
    image->setPixmap(logo(64));
    image->setFixedSize(64, 64);
    auto *nom = new QLabel("Smart Weather\nManagement", page);
    nom->setObjectName("marqueNom");
    entete->addWidget(image);
    entete->addWidget(nom);
    entete->addStretch();
    auto *slogan = new QLabel("Monitor.\nPredict.\nManage.", page);
    slogan->setObjectName("slogan");
    auto *phrase = new QLabel("Vos stations, vos équipements et vos équipes, au même endroit.", page);
    phrase->setObjectName("phrase");
    phrase->setWordWrap(true);
    marque->addLayout(entete);
    marque->addStretch(1);
    marque->addWidget(slogan);
    marque->addWidget(phrase);
    marque->addStretch(2);

    ligne->addLayout(marque, 1);
    ligne->addWidget(carte, 0, Qt::AlignVCenter);
    carte->setFixedWidth(430);

    if (auto *ancien = carte->findChild<QLabel *>("logoLogin"))
        ancien->hide();
    const QList<QLineEdit *> champs = carte->findChildren<QLineEdit *>();
    for (QLineEdit *c : champs)
        c->setMinimumHeight(48);

    page->setStyleSheet(
        "QLabel { background: transparent; }"
        "QLabel#marqueNom { color: #1B2A41; font-size: 20px; font-weight: bold; }"
        "QLabel#slogan { color: #1B2A41; font-size: 56px; font-weight: bold; }"
        "QLabel#phrase { color: #3E5670; font-size: 16px; }"
        "QFrame#carteLogin { background: rgba(255,255,255,225); border: 1px solid white;"
        " border-radius: 26px; }"
        "QLabel#titreLogin { color: #1B2A41; font-size: 28px; font-weight: bold; }"
        "QLabel#sousLogin { color: #5B6B7F; font-size: 13px; }"
        "QLabel#questionLogin { color: #1B2A41; font-weight: bold; background: #EAF6F8;"
        " border-radius: 10px; padding: 10px; }"
        "QLineEdit { border: 2px solid transparent; border-radius: 14px; padding: 0 14px;"
        " background: #EEF4F7; color: #1B2A41; font-size: 14px; }"
        "QLineEdit:focus { border: 2px solid #1FA7B8; background: white; }"
        "QCheckBox { color: #1B2A41; font-size: 13px; background: transparent; }"
        "QPushButton#btnLogin { color: white; border: none; border-radius: 16px; padding: 14px;"
        " font-weight: bold; font-size: 15px; background: qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        " stop:0 #1FA7B8, stop:1 #5B6FE0); }"
        "QPushButton#btnLogin:hover { background: qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        " stop:0 #178C9B, stop:1 #4A5CCB); }"
        "QPushButton#btnLogin:disabled { background: #B7D9E2; }"
        "QPushButton#lien { background: transparent; border: none; color: #117A8A; padding: 4px; }"
        "QPushButton#lien:hover { text-decoration: underline; }");

    new FondCiel(page);
}

bool Identite::confirmerDeconnexion(QWidget *fenetre)
{
    // Voile qui assombrit l'application derriere la fenetre
    QWidget voile(fenetre);
    voile.setAttribute(Qt::WA_StyledBackground);
    voile.setStyleSheet("background: rgba(15, 25, 45, 120);");
    voile.setGeometry(fenetre->rect());
    voile.show();
    voile.raise();

    QDialog boite(fenetre, Qt::Dialog | Qt::FramelessWindowHint);
    boite.setAttribute(Qt::WA_TranslucentBackground);
    boite.setModal(true);
    auto *marge = new QVBoxLayout(&boite);
    marge->setContentsMargins(24, 24, 24, 24);
    auto *carte = new QFrame(&boite);
    carte->setObjectName("carteSortie");
    marge->addWidget(carte);
    auto *ombre = new QGraphicsDropShadowEffect(carte);
    ombre->setBlurRadius(32);
    ombre->setOffset(0, 8);
    ombre->setColor(QColor(10, 20, 40, 90));
    carte->setGraphicsEffect(ombre);

    auto *colonne = new QVBoxLayout(carte);
    colonne->setContentsMargins(28, 26, 28, 24);
    colonne->setSpacing(16);

    // Icone de deconnexion : une porte et une fleche
    QPixmap icone(128, 128);
    icone.setDevicePixelRatio(2);
    icone.fill(Qt::transparent);
    {
        QPainter p(&icone);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#FDEEEE"));
        p.drawEllipse(0, 0, 64, 64);
        p.setPen(QPen(QColor("#D64545"), 3.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF({ { 32, 19 }, { 20, 19 }, { 20, 45 }, { 32, 45 } }));
        p.drawLine(QPointF(29, 32), QPointF(46, 32));
        p.drawPolyline(QPolygonF({ { 40, 26 }, { 46, 32 }, { 40, 38 } }));
    }
    auto *image = new QLabel;
    image->setPixmap(icone);
    image->setAlignment(Qt::AlignCenter);
    colonne->addWidget(image);

    auto *message = new QLabel("Voulez-vous vraiment vous déconnecter ?");
    message->setObjectName("messageSortie");
    message->setAlignment(Qt::AlignCenter);
    colonne->addWidget(message);

    auto *boutons = new QHBoxLayout;
    boutons->setSpacing(12);
    auto *annuler = new QPushButton("Annuler");
    annuler->setObjectName("annuler");
    annuler->setDefault(true);
    auto *quitter = new QPushButton("Se déconnecter");
    quitter->setObjectName("quitter");
    quitter->setAutoDefault(false);
    for (QPushButton *b : { annuler, quitter })
    {
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumSize(150, 40);
        boutons->addWidget(b);
    }
    colonne->addLayout(boutons);
    QObject::connect(annuler, &QPushButton::clicked, &boite, &QDialog::reject);
    QObject::connect(quitter, &QPushButton::clicked, &boite, &QDialog::accept);

    boite.setStyleSheet(
        "QFrame#carteSortie { background: white; border-radius: 20px; }"
        "QLabel { background: transparent; }"
        "QLabel#messageSortie { color: #1B2A41; font-size: 16px; font-weight: bold; }"
        "QPushButton { border-radius: 12px; font-size: 14px; font-weight: bold; }"
        "QPushButton#annuler { background: #F1F5F8; color: #1B2A41; border: 1px solid #D5E2EA; }"
        "QPushButton#annuler:hover { background: #E3ECF2; }"
        "QPushButton#quitter { background: #D64545; color: white; border: none; }"
        "QPushButton#quitter:hover { background: #B93232; }");

    boite.adjustSize();
    boite.move(fenetre->mapToGlobal(fenetre->rect().center()) - boite.rect().center());
    QPropertyAnimation apparition(&boite, "windowOpacity");
    apparition.setStartValue(0.0);
    apparition.setEndValue(1.0);
    apparition.setDuration(180);
    apparition.start();
    return boite.exec() == QDialog::Accepted;
}
