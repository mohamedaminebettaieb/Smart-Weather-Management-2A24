#include "habillage.h"
#include "weatherwidgets.h"

#include <QApplication>
#include <QDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QGroupBox>
#include <QHeaderView>
#include <QEvent>
#include <QResizeEvent>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QMainWindow>
#include <QScrollArea>
#include <QStackedWidget>
#include <QLabel>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSqlQuery>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace
{
// Affiche les statuts (Actif, Maintenance...) sous forme de pastilles colorees
class PastilleStatut : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        return QStyledItemDelegate::sizeHint(option, index) + QSize(28, 0);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        const QString texte = index.data().toString().trimmed();
        const QString t = texte.toLower();
        QColor fond, encre;
        if (t == "actif" || t == "active")
        {
            fond = QColor("#E3F6EC"); encre = QColor("#14804A");
        }
        else if (t == "inactif" || t == "inactive" || t == "hors service")
        {
            fond = QColor("#FDEEEE"); encre = QColor("#B93232");
        }
        else if (t == "maintenance" || t == "en maintenance")
        {
            fond = QColor("#FFF3DC"); encre = QColor("#9A6200");
        }
        else
        {
            QStyledItemDelegate::paint(p, option, index);
            return;
        }

        QStyleOptionViewItem o = option;
        initStyleOption(&o, index);
        o.text.clear();
        const QWidget *w = option.widget;
        (w ? w->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &o, p, w);

        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QFont f = o.font;
        f.setBold(true);
        p->setFont(f);
        const int largeur = qMin(QFontMetrics(f).horizontalAdvance(texte) + 22,
                                 option.rect.width() - 6);
        const int hauteur = qMin(22, option.rect.height() - 2);
        const QRectF r(option.rect.center().x() - largeur / 2.0,
                       option.rect.center().y() - hauteur / 2.0 + 0.5, largeur, hauteur);
        p->setPen(Qt::NoPen);
        p->setBrush(fond);
        p->drawRoundedRect(r, hauteur / 2.0, hauteur / 2.0);
        p->setPen(encre);
        p->drawText(r, Qt::AlignCenter, texte);
        p->restore();
    }
};

// Couleur du bandeau selon la meteo affichee sur l'accueil
QString degradeBandeau()
{
    QString debut = "#1B2A41", fin = "#1FA7B8";
    const QVariant v = qApp->property("ambiance");
    switch (v.isValid() ? Ambiance(v.toInt()) : Ambiance::Secours)
    {
    case Ambiance::Soleil:   debut = "#1565A8"; fin = "#2BB3C0"; break;
    case Ambiance::Nuages:   debut = "#3D5168"; fin = "#6F8CA6"; break;
    case Ambiance::Pluie:    debut = "#1E3550"; fin = "#3F7391"; break;
    case Ambiance::Orage:    debut = "#1C1F3B"; fin = "#4B4A7D"; break;
    case Ambiance::Nuit:     debut = "#0E1830"; fin = "#2B4170"; break;
    case Ambiance::Couchant: debut = "#4A3466"; fin = "#D9714A"; break;
    case Ambiance::Secours:  break;
    }
    return QString("#header { background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
                   " stop:0 %1, stop:1 %2); border-radius: 18px; }")
        .arg(debut, fin);
}

const char *STYLE_COMMUN = R"(
    QMainWindow, #content { background: #FFFFFF; }
    #headerTitle, #headerSubtitle, #headerSub, #headerInfo { background: transparent; }
    #headerTitle { color: white; }
    #headerSubtitle, #headerSub { color: #E3F4F7; }

    QGroupBox, #card {
        background: #F5F8FA; border: 1px solid #E3ECF2; border-radius: 16px; color: #1B2A41;
    }
    QGroupBox::title { background: transparent; color: #1B2A41; }
    #card #cardTitle, #cardTitle { color: #1B2A41; }
    #statCard { background: white; border: 1px solid #E3ECF2; border-radius: 12px; }

    QLineEdit, QSpinBox, QDoubleSpinBox, QDateEdit, QComboBox, QTextEdit {
        background: white; border: 1px solid #D5E2EA; border-radius: 10px; color: #1B2A41;
        selection-background-color: #1FA7B8; selection-color: white;
    }
    QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus,
    QComboBox:focus, QTextEdit:focus { border: 2px solid #1FA7B8; }
    QLineEdit:read-only { background: #EDF3F6; }

    QPushButton {
        background: white; color: #1B2A41; border: 1px solid #D5E2EA; border-radius: 10px;
        padding: 4px 9px; min-height: 18px; font-size: 13px;
    }
    #headerTitle { font-family: "Segoe UI", "Inter"; font-size: 20px; font-weight: bold; color: white; padding: 0; }
    #headerSubtitle, #headerSub { font-family: "Segoe UI", "Inter"; font-size: 11px; font-weight: normal;
                                  color: #E6F4F7; padding: 0; }
    QScrollArea#defilementPage > QWidget > QWidget, #content { background: white; }
    #headerInfo { color: white; font-size: 13px; font-weight: bold; background: transparent; }
    QLineEdit, QSpinBox, QDoubleSpinBox, QDateEdit, QComboBox { padding: 0 10px; min-height: 26px; max-height: 26px; }
    QTextEdit { min-height: 26px; max-height: 26px; padding: 0 6px; }
    QComboBox::drop-down, QDateEdit::drop-down { border: none; width: 24px; }
    QScrollArea#defilementPage { border: none; background: #FFFFFF; }
    QPushButton:hover { background: #EAF6F8; border-color: #1FA7B8; color: #117A8A; }
    QPushButton:pressed { background: #DCF2F5; }
    QPushButton#primaryButton, QPushButton#primary { background: #1FA7B8; color: white; border: none; }
    QPushButton#primaryButton:hover, QPushButton#primary:hover { background: #178C9B; color: white; }
    QPushButton#primaryButton:pressed, QPushButton#primary:pressed { background: #11707D; }
    QPushButton#deleteButton, QPushButton#danger { color: #D64545; border: 1px solid #F1CACA; }
    QPushButton#deleteButton:hover, QPushButton#danger:hover { background: #FDEEEE; color: #B93232; }

    QTableWidget {
        background: white; border: 1px solid #E3ECF2; border-radius: 12px;
        gridline-color: #EDF2F6; alternate-background-color: #F8FBFC;
        selection-background-color: #DCF2F5; selection-color: #1B2A41;
    }
    QHeaderView, QTableCornerButton::section { background: #EAF6F8; border: none; }
    QHeaderView::section {
        padding: 5px 10px; font-weight: bold;
        background: #EAF6F8; color: #117A8A; border: none; border-bottom: 2px solid #BFE4EA;
    }
    #locationList { background: #EAF6F8; border-radius: 10px; color: #1B2A41; }

    QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
    QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
    QScrollBar::handle { background: #C5D6E0; border-radius: 4px; min-height: 28px; min-width: 28px; }
    QScrollBar::handle:hover { background: #1FA7B8; }
    QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)";

// Valeurs de base des autres modules (la page utilisateurs n'a pas de style commun avec eux)
const char *STYLE_UTILISATEURS = R"(
    QWidget { font-family: 'Segoe UI', Arial; font-size: 13px; color: #1B2A41; }
    #corps, #appUtilisateurs, #appUtilisateurs > QWidget { background: #FFFFFF; }
    #headerTitle { font-size: 26px; font-weight: bold; }
    #headerSub { font-size: 13px; }
    #headerInfo { color: white; font-size: 14px; font-weight: bold; }
    #cardTitle { font-size: 15px; font-weight: bold; }
    QPushButton { padding: 9px 15px; min-height: 20px; }
    QLineEdit, QComboBox { padding: 4px 10px; min-height: 26px; }
    QHeaderView::section { padding: 9px; font-weight: bold; }
    QTableWidget::item { padding: 6px; }
)";

const char *STYLE_DIALOGUES = R"(
    QMessageBox { background: #FFFFFF; }
    QMessageBox QLabel { color: #1B2A41; font-size: 13px; }
    QMessageBox QPushButton {
        background: white; color: #1B2A41; border: 1px solid #D5E2EA; border-radius: 10px;
        padding: 8px 18px; min-width: 60px;
    }
    QMessageBox QPushButton:hover { background: #EAF6F8; border-color: #1FA7B8; color: #117A8A; }
)";

// Memes dimensions sur toutes les pages (bandeau, champs, boutons, tableaux)
void normaliser(QWidget *racine)
{
    const QList<QWidget *> bandeaux = racine->findChildren<QWidget *>("header");
    for (QWidget *bandeau : bandeaux)
    {
        bandeau->setFixedHeight(58);
        bandeau->setAttribute(Qt::WA_StyledBackground);
        if (bandeau->layout())
            bandeau->layout()->setContentsMargins(20, 2, 20, 2);
        const QList<QLabel *> textes = bandeau->findChildren<QLabel *>();
        for (QLabel *t : textes)
        {
            const QString n = t->objectName();
            t->setStyleSheet(QString());
            if (n != "headerTitle" && n != "headerSubtitle" && n != "headerSub")
                t->setObjectName("headerInfo");
        }
        if (QWidget *colonne = bandeau->parentWidget())
        {
            if (colonne->layout())
            {
                colonne->layout()->setContentsMargins(12, 8, 12, 8);
                colonne->layout()->setSpacing(8);
            }
        }
    }

    const QList<QWidget *> widgets = racine->findChildren<QWidget *>();
    for (QWidget *w : widgets)
    {
        if (auto *liste = qobject_cast<QComboBox *>(w))
        {
            liste->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            liste->setMinimumContentsLength(7);
        }
        const bool champ = qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractSpinBox *>(w)
                           || (qobject_cast<QLineEdit *>(w)
                               && !qobject_cast<QComboBox *>(w->parentWidget())
                               && !qobject_cast<QAbstractSpinBox *>(w->parentWidget()));
        if (champ)
        {
            if (w->minimumWidth() > 140)
                w->setMinimumWidth(140);
        }
        if (auto *bouton = qobject_cast<QPushButton *>(w))
        {
            // Les petits boutons d'action des tableaux gardent leur taille
            bool dansTableau = false;
            for (QWidget *p = w->parentWidget(); p; p = p->parentWidget())
                dansTableau = dansTableau || qobject_cast<QTableWidget *>(p);
            if (!dansTableau)
                bouton->setMinimumHeight(28);
        }
        if (auto *t = qobject_cast<QTableWidget *>(w))
        {
            t->verticalHeader()->setVisible(false);
            t->verticalHeader()->setDefaultSectionSize(30);
            t->horizontalHeader()->setMinimumSectionSize(48);
            t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
            t->horizontalHeader()->setStretchLastSection(true);
            t->setMinimumHeight(60);      // le tableau defile a l'interieur
        }
    }
}

// Marges et dessins resserres : la page doit tenir sans defiler
void compacter(QWidget *racine)
{
    const QList<QGroupBox *> boites = racine->findChildren<QGroupBox *>();
    for (QGroupBox *boite : boites)
    {
        QLayout *l = boite->layout();
        if (!l)
            continue;
        const QMargins m = l->contentsMargins();
        l->setContentsMargins(m.left(), qMin(m.top(), boite->title().isEmpty() ? 8 : 18),
                              m.right(), qMin(m.bottom(), 8));
        if (auto *grille = qobject_cast<QGridLayout *>(l))
            grille->setVerticalSpacing(6);
        else
            l->setSpacing(qMin(l->spacing() < 0 ? 6 : l->spacing(), 6));
    }
    const QList<QWidget *> widgets = racine->findChildren<QWidget *>();
    for (QWidget *w : widgets)
    {
        if (w->minimumHeight() == 170)        // graphiques en anneau
            w->setMinimumHeight(96);
        else if (w->minimumHeight() == 140 || w->minimumHeight() == 150)
            w->setMinimumHeight(112);         // statistiques et carte des bureaux
        if (w->maximumHeight() == 140)        // carte statistiques des equipements
            w->setMaximumHeight(158);
        // Code QR des equipements
        if (w->maximumHeight() == 225)
        {
            w->setMinimumHeight(165);
            w->setMaximumHeight(175);
        }
        if (w->minimumSize() == QSize(170, 170) && w->maximumSize() == QSize(170, 170))
            w->setFixedSize(120, 120);        // anneau des utilisateurs
        if (qobject_cast<QLabel *>(w) && w->maximumSize() == QSize(190, 190))
            w->setFixedSize(132, 132);
    }
}

// Station : la temperature du capteur passe dans la fiche (barre d'actions trop large)
void deplacerTemperature(QWidget *page)
{
    QPushButton *bouton = nullptr;
    const QList<QPushButton *> boutons = page->findChildren<QPushButton *>();
    for (QPushButton *b : boutons)
        if (b->text() == QStringLiteral("Température actuelle"))
            bouton = b;
    if (!bouton || !bouton->parentWidget() || !bouton->parentWidget()->layout())
        return;
    QLayout *barre = bouton->parentWidget()->layout();
    QWidget *mesure = nullptr;
    if (QLayoutItem *suivant = barre->itemAt(barre->indexOf(bouton) + 1))
        mesure = suivant->widget();

    const QList<QGroupBox *> fiches = page->findChildren<QGroupBox *>();
    for (QGroupBox *fiche : fiches)
    {
        auto *grille = qobject_cast<QGridLayout *>(fiche->layout());
        if (!grille)
            continue;
        auto *ligne = new QHBoxLayout;
        barre->removeWidget(bouton);
        ligne->addWidget(bouton);
        if (mesure)
        {
            barre->removeWidget(mesure);
            ligne->addWidget(mesure);
        }
        ligne->addStretch();
        grille->addLayout(ligne, 3, 2, 1, 2);
        return;
    }
}

// Page fixe : le contenu prend exactement la place disponible. Les barres
// n'apparaissent que si la fenetre est plus petite que le minimum lisible.
class ZonePage : public QScrollArea
{
public:
    explicit ZonePage(QWidget *contenu)
    {
        setObjectName("defilementPage");
        setFrameShape(QFrame::NoFrame);
        setWidget(contenu);
        contenu->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override
    {
        const bool resultat = QScrollArea::eventFilter(objet, evenement);
        if (objet == widget() && evenement->type() == QEvent::LayoutRequest)
            ajuster();
        return resultat;
    }
    void resizeEvent(QResizeEvent *evenement) override
    {
        QScrollArea::resizeEvent(evenement);
        ajuster();
    }

private:
    void ajuster()
    {
        QWidget *contenu = widget();
        if (!contenu)
            return;
        const QSize mini = contenu->minimumSizeHint().expandedTo(contenu->minimumSize());
        contenu->resize(maximumViewportSize().expandedTo(mini));
    }
};

QScrollArea *envelopper(QWidget *contenu)
{
    return new ZonePage(contenu);
}

bool estCarte(const QWidget *w)
{
    return qobject_cast<const QGroupBox *>(w) || w->objectName() == QLatin1String("card");
}

// Cartes de premier niveau (pas de carte dans une carte)
QList<QWidget *> cartes(QWidget *page)
{
    QList<QWidget *> liste;
    const QList<QWidget *> tous = page->findChildren<QWidget *>();
    for (QWidget *w : tous)
    {
        if (!estCarte(w) || w->window() != page->window())
            continue;
        bool imbriquee = false;
        for (QWidget *p = w->parentWidget(); p && p != page; p = p->parentWidget())
            imbriquee = imbriquee || estCarte(p);
        if (!imbriquee)
            liste << w;
    }
    return liste;
}

void ouvrirCarte(QWidget *page)
{
    QDialog d(page);
    d.setWindowTitle("Carte des stations - Tunisie");
    d.resize(520, 720);
    auto *v = new QVBoxLayout(&d);
    auto *info = new QLabel("Cliquez sur une station pour la sélectionner dans la liste.");
    info->setWordWrap(true);
    v->addWidget(info);
    auto *carte = new CarteStations;
    v->addWidget(carte, 1);

    QVector<CarteStations::Point> points;
    QSqlQuery q;
    if (q.exec("SELECT NOM_STATION, LOCALISATION_STATION, STATUT_STATION, "
               "LATITUDE, LONGITUDE FROM STATIONS ORDER BY ID_STATION"))
    {
        while (q.next())
        {
            CarteStations::Point s;
            s.nom = q.value(0).toString();
            s.lieu = q.value(1).toString();
            s.etat = q.value(2).toString();
            s.latitude = q.value(3).toDouble();
            s.longitude = q.value(4).toDouble();
            if (s.latitude != 0.0 || s.longitude != 0.0)
                points.append(s);
        }
    }
    if (points.isEmpty())
        info->setText("Aucune station localisée à afficher.");
    carte->setStations(points);

    carte->surClic = [page, &d, points](int i)
    {
        if (i < 0 || i >= points.size())
            return;
        const QList<QTableWidget *> tables = page->findChildren<QTableWidget *>();
        for (QTableWidget *t : tables)
        {
            for (int r = 0; r < t->rowCount(); ++r)
            {
                if (!t->item(r, 1) || t->item(r, 1)->text() != points.at(i).nom)
                    continue;
                t->selectRow(r);
                t->scrollToItem(t->item(r, 1));
                emit t->cellClicked(r, 0);   // remplit le formulaire comme un clic
                d.accept();
                return;
            }
        }
    };
    d.exec();
}
}

void Habillage::preparer(QWidget *page)
{
    page->setProperty("styleModule", page->styleSheet());
    page->setStyleSheet(page->styleSheet() + STYLE_COMMUN + degradeBandeau());

    const QList<QPushButton *> boutons = page->findChildren<QPushButton *>();
    for (QPushButton *b : boutons)
        b->setCursor(Qt::PointingHandCursor);

    const QList<QTableWidget *> tables = page->findChildren<QTableWidget *>();
    for (QTableWidget *t : tables)
        t->setItemDelegate(new PastilleStatut(t));

    normaliser(page);
    page->setMinimumSize(0, 0);   // sinon la page depasse de la fenetre (menu deduit)
    if (auto *fenetre = qobject_cast<QMainWindow *>(page))
    {
        if (QWidget *contenu = fenetre->takeCentralWidget())
            fenetre->setCentralWidget(envelopper(contenu));
    }

    deplacerTemperature(page);
    compacter(page);
    // Graphique des equipements : un peu plus grand pour que le texte tienne
    const QList<QWidget *> dessins = page->findChildren<QWidget *>();
    for (QWidget *d : dessins)
        if (d->minimumSize() == QSize(100, 100) && d->maximumSize() == QSize(100, 100))
            d->setFixedSize(118, 118);
    // Statistiques des techniciens : assez large pour le graphique
    const QList<QGroupBox *> groupes = page->findChildren<QGroupBox *>();
    for (QGroupBox *g : groupes)
        if (g->title().endsWith(QStringLiteral("Statistiques")))
            g->setMinimumWidth(316);
    // Les phrases d'aide passent a la ligne au lieu d'elargir la page
    const QList<QLabel *> aides = page->findChildren<QLabel *>();
    for (QLabel *a : aides)
        if (a->text().startsWith(QStringLiteral("Sélectionnez une ligne")))
        {
            a->setWordWrap(true);
            a->setMinimumWidth(150);
        }

    // Page des stations : bouton qui ouvre la carte de la Tunisie
    if (auto *liste = page->findChild<QLabel *>("locationList"))
    {
        auto *boite = liste->parentWidget();
        if (boite && boite->layout())
        {
            auto *bouton = new QPushButton("🗺  Voir la carte de la Tunisie");
            bouton->setObjectName("primaryButton");
            bouton->setCursor(Qt::PointingHandCursor);
            boite->layout()->addWidget(bouton);
            // Liste des stations : elle defile dans son cadre si elle est longue
            auto *zone = new QScrollArea;
            zone->setObjectName("defilementListe");
            zone->setWidgetResizable(true);
            zone->setFrameShape(QFrame::NoFrame);
            zone->setMinimumHeight(48);
            delete boite->layout()->replaceWidget(liste, zone);
            zone->setWidget(liste);
            QObject::connect(bouton, &QPushButton::clicked, page,
                             [page]() { ouvrirCarte(page); });
        }
    }
}

QString Habillage::styleDialogues()
{
    return QString(STYLE_DIALOGUES);
}

void Habillage::preparerUtilisateurs(QWidget *fenetre)
{
    auto *entete = fenetre->findChild<QFrame *>("entete");
    if (!entete || !entete->parentWidget() || !entete->parentWidget()->parentWidget())
        return;
    QWidget *app = entete->parentWidget()->parentWidget();   // page apres connexion

    // Memes noms que les autres modules : le style commun s'applique tel quel
    const QList<QWidget *> tous = app->findChildren<QWidget *>();
    for (QWidget *w : tous)
    {
        const QString n = w->objectName();
        if (n == "entete")             w->setObjectName("header");
        else if (n == "titrePage")     w->setObjectName("headerTitle");
        else if (n == "sousTitre")     w->setObjectName("headerSub");
        else if (n == "enteteInfo")    w->setObjectName("headerInfo");
        else if (n == "carte" || n == "carteStats" || n == "carteNuit") w->setObjectName("card");
        else if (n == "titreCarte")    w->setObjectName("cardTitle");
        else if (n == "btnPrimaire")   w->setObjectName("primaryButton");
        else if (n == "btnDanger")     w->setObjectName("deleteButton");
        else if (n == "btnSecondaire") w->setObjectName(QString());
        else if (n == "btnDeconnexion") w->hide();      // remplace par le bouton de la sidebar
    }

    app->setObjectName("appUtilisateurs");
    app->setProperty("styleModule", QString(STYLE_UTILISATEURS));
    app->setStyleSheet(QString(STYLE_UTILISATEURS) + STYLE_COMMUN + degradeBandeau());
    fenetre->setStyleSheet(STYLE_DIALOGUES);

    const QList<QPushButton *> boutons = app->findChildren<QPushButton *>();
    for (QPushButton *b : boutons)
        b->setCursor(Qt::PointingHandCursor);
    const QList<QTableWidget *> tables = app->findChildren<QTableWidget *>();
    for (QTableWidget *t : tables)
        t->setItemDelegate(new PastilleStatut(t));

    normaliser(app);
    compacter(app);
    fenetre->setMinimumSize(0, 0);
    app->setMinimumSize(0, 0);
    if (auto *corps = app->findChild<QFrame *>("corps"))
        corps->layout()->setContentsMargins(0, 0, 0, 0);
    const QList<QFrame *> fiches = app->findChildren<QFrame *>("card");
    for (QFrame *f : fiches)
        if (f->minimumWidth() == 430)
            f->setFixedWidth(340);          // colonne de droite moins large
    if (auto *legende = app->findChild<QLabel *>("legende"))
        legende->setMinimumWidth(0);
    if (auto *pile = qobject_cast<QStackedWidget *>(app->parentWidget()))
    {
        const int rang = pile->indexOf(app);
        pile->removeWidget(app);
        pile->insertWidget(rang, envelopper(app));
    }
}

void Habillage::afficher(QWidget *page)
{
    if (!page->property("styleModule").isValid())
    {
        // Gestion des utilisateurs : le style est porte par la page interne
        if (QWidget *app = page->findChild<QWidget *>("appUtilisateurs"))
            page = app;
    }
    const QVariant module = page->property("styleModule");
    if (!module.isValid())
        return;                       // page non habillee (accueil)

    const QString style = module.toString() + STYLE_COMMUN + degradeBandeau();
    if (style != page->styleSheet())
        page->setStyleSheet(style);

    // Apparition progressive des cartes, puis ombre legere
    const QList<QWidget *> liste = cartes(page);
    int rang = 0;
    for (QWidget *carte : liste)
    {
        auto *opacite = new QGraphicsOpacityEffect(carte);
        opacite->setOpacity(0.0);
        carte->setGraphicsEffect(opacite);

        auto *anim = new QPropertyAnimation(opacite, "opacity", opacite);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setDuration(320);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(anim, &QPropertyAnimation::finished, carte, [carte]()
        {
            // Pas d'ombre autour des tableaux : l'affichage reste fluide
            if (!carte->findChild<QTableWidget *>())
            {
                auto *ombre = new QGraphicsDropShadowEffect(carte);
                ombre->setBlurRadius(20);
                ombre->setOffset(0, 4);
                ombre->setColor(QColor(27, 42, 65, 30));
                carte->setGraphicsEffect(ombre);
            }
            else
            {
                carte->setGraphicsEffect(nullptr);
            }
        }, Qt::QueuedConnection);
        QTimer::singleShot(60 * rang++, opacite, [anim]() { anim->start(); });
    }
}
