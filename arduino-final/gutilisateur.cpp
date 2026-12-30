#include "gutilisateur.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QMessageBox>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QPrinter>
#include <QTextDocument>
#include <QDir>
#include <QCryptographicHash>
#include <QTimer>
#include <QGraphicsDropShadowEffect>
#include <algorithm>

// Compte de démonstration (sans base de données) : 1 = actif, 0 = désactivé.
// Mettre à 0 quand le vrai système de rôles sera prêt.
#define LOGIN_DEMO_ACTIF 1
#define LOGIN_DEMO_EMAIL "ahmed@gmail.com"
#define LOGIN_DEMO_MDP   "1234"

// ============================================================
// CONSTRUCTEUR / DESTRUCTEUR
// ============================================================

Gutilisateur::Gutilisateur(QWidget *parent)
    : QMainWindow(parent)
{
    idEnEdition = -1;
    utilisateurConnecte = -1;
    loginEchecs = 0;
    recupId = -1;
    recupEssais = 0;
    recupBloqueJusqua = QDateTime();
    labelActivite = 0;

    // Liste des rôles (modifie-la ici si besoin)
    rolesDisponibles << "Administrateur"
                     << "Responsable RH"
                     << "Technicien"
                     << "Météorologue"
                     << "Ingénieur"
                     << "Responsable de station";

    questionsSecretes << "Quel est le nom de ton premier animal de compagnie ?"
                      << "Dans quelle ville es-tu né(e) ?"
                      << "Quel est le prénom de ton meilleur(e) ami(e) d'enfance ?"
                      << "Quel est le nom de ton école primaire ?"
                      << "Quel est ton plat préféré ?"
                      << "Quel est le nom de jeune fille de ta mère ?";

    construireInterface();

    // Chargement des utilisateurs depuis la base de données
    QString err;
    utilisateurs = Utilisateur::afficher(&err);

    if (!err.isEmpty())
        QMessageBox::warning(this, "Base de données",
                             "Chargement impossible :\n" + err);

    trierUtilisateurs();
    mettreAJourStatistiques();
    viderFormulaire();
}

Gutilisateur::~Gutilisateur()
{
}


// ============================================================
// INTERFACE
// ============================================================

void Gutilisateur::construireInterface()
{
    setWindowTitle("Smart Weather Management - Gestion des utilisateurs");
    setMinimumSize(1200, 660);
    resize(1366, 740);
    setWindowState(Qt::WindowMaximized);

    pile = new QStackedWidget(this);
    setCentralWidget(pile);

    construireLogin();                 // page 0 : accueil / connexion

    centralWidget = new QWidget();     // page 1 : application
    pile->addWidget(centralWidget);
    pile->setCurrentIndex(0);

    QHBoxLayout *principal = new QHBoxLayout(centralWidget);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);


    // ========================================================
    // MENU GAUCHE
    // ========================================================

    QFrame *menu = new QFrame();
    menu->setObjectName("menu");
    menu->setFixedWidth(235);

    QVBoxLayout *lm = new QVBoxLayout(menu);
    lm->setContentsMargins(12, 28, 12, 15);
    lm->setSpacing(6);

    QLabel *soleil = new QLabel("☀");
    soleil->setObjectName("logoSoleil");
    soleil->setAlignment(Qt::AlignCenter);

    QLabel *logoTexte = new QLabel("SMART WEATHER\nMANAGEMENT");
    logoTexte->setObjectName("logoTexte");
    logoTexte->setAlignment(Qt::AlignCenter);

    lm->addWidget(soleil);
    lm->addWidget(logoTexte);
    lm->addSpacing(30);

    btnDashboard    = new QPushButton("⌂   Accueil");
    btnBureaux      = new QPushButton("🏢   Gestion de bureau");
    btnEquipements  = new QPushButton("⚙   Gestion des équipements");
    btnTechniciens  = new QPushButton("👷   Gestion des techniciens");
    btnStations     = new QPushButton("📡   Gestion des stations");
    btnUtilisateurs = new QPushButton("👤   Gestion des utilisateurs");

    btnUtilisateurs->setCheckable(true);
    btnUtilisateurs->setChecked(true);

    lm->addWidget(btnDashboard);
    lm->addWidget(btnBureaux);
    lm->addWidget(btnEquipements);
    lm->addWidget(btnTechniciens);
    lm->addWidget(btnStations);
    lm->addWidget(btnUtilisateurs);
    lm->addStretch();

    principal->addWidget(menu);


    // ========================================================
    // COLONNE DROITE (en-tête + corps)
    // ========================================================

    QWidget *droite = new QWidget();
    QVBoxLayout *ld = new QVBoxLayout(droite);
    ld->setContentsMargins(0, 0, 0, 0);
    ld->setSpacing(0);


    // ---------- EN-TETE ----------
    QFrame *entete = new QFrame();
    entete->setObjectName("entete");
    entete->setFixedHeight(84);

    QHBoxLayout *le = new QHBoxLayout(entete);
    le->setContentsMargins(24, 14, 24, 10);
    le->setSpacing(10);

    QVBoxLayout *textes = new QVBoxLayout();
    titre = new QLabel("Gestion des utilisateurs");
    titre->setObjectName("titrePage");
    QLabel *sousTitre = new QLabel("Gérez les utilisateurs, leurs rôles et leurs accès");
    sousTitre->setObjectName("sousTitre");
    textes->addStretch();
    textes->addWidget(titre);
    textes->addWidget(sousTitre);
    textes->addStretch();

    labelDate = new QLabel();
    labelDate->setObjectName("enteteInfo");

    labelHeure = new QLabel();
    labelHeure->setObjectName("enteteInfo");

    labelConnecte = new QLabel("•  Administrateur");
    labelConnecte->setObjectName("enteteInfo");

    QPushButton *btnDeconnexion = new QPushButton("⏻  Déconnexion");
    btnDeconnexion->setObjectName("btnDeconnexion");
    btnDeconnexion->setCursor(Qt::PointingHandCursor);
    connect(btnDeconnexion, SIGNAL(clicked()), this, SLOT(deconnecter()));

    le->addLayout(textes);
    le->addStretch();
    le->addWidget(labelDate);
    le->addWidget(labelHeure);
    le->addWidget(labelConnecte);
    le->addWidget(btnDeconnexion);

    QTimer *horloge = new QTimer(this);
    connect(horloge, SIGNAL(timeout()), this, SLOT(majHorloge()));
    horloge->start(1000);
    majHorloge();

    ld->addWidget(entete);


    // ---------- CORPS (tout tient sur une seule page) ----------
    QFrame *corps = new QFrame();
    corps->setObjectName("corps");

    QVBoxLayout *lc = new QVBoxLayout(corps);
    lc->setContentsMargins(24, 6, 24, 16);
    lc->setSpacing(14);


    // ========================================================
    // FORMULAIRE (en haut, toujours visible)
    // ========================================================

    QFrame *carteForm = new QFrame();
    carteForm->setObjectName("carte");

    QVBoxLayout *lf = new QVBoxLayout(carteForm);
    lf->setContentsMargins(22, 12, 22, 12);
    lf->setSpacing(8);

    QLabel *titreForm = new QLabel("👤  Informations de l'utilisateur");
    titreForm->setObjectName("titreCarte");

    erreur = new QLabel();

    QHBoxLayout *ligneTitre = new QHBoxLayout();
    ligneTitre->addWidget(titreForm);
    ligneTitre->addStretch();
    ligneTitre->addWidget(erreur);

    lf->addLayout(ligneTitre);

    champId = new QLineEdit();
    champNom = new QLineEdit();
    champPrenom = new QLineEdit();

    champTel = new QLineEdit();
    champTel->setMaxLength(8);
    champTel->setPlaceholderText("8 chiffres");

    champEmail = new QLineEdit();
    champEmail->setPlaceholderText("exemple@mail.com");

    champRole = new QComboBox();
    champRole->addItems(rolesDisponibles);

    champMdp = new QLineEdit();
    champMdp->setEchoMode(QLineEdit::Password);

    champQuestion = new QComboBox();
    champQuestion->addItems(questionsSecretes);
    champReponse = new QLineEdit();
    champReponse->setPlaceholderText("Réponse à la question secrète");

    infoAcces = new QLabel();
    infoAcces->setObjectName("petit");

    auto etiquette = [](const QString &texte) -> QLabel *
    {
        QLabel *l = new QLabel(texte);
        l->setObjectName("labelChamp");
        return l;
    };

    QGridLayout *g = new QGridLayout();
    g->setHorizontalSpacing(14);
    g->setVerticalSpacing(8);

    g->addWidget(etiquette("ID Utilisateur :"), 0, 0);
    g->addWidget(champId, 0, 1);
    g->addWidget(etiquette("Nom :"), 0, 2);
    g->addWidget(champNom, 0, 3);

    g->addWidget(etiquette("Prénom :"), 1, 0);
    g->addWidget(champPrenom, 1, 1);
    g->addWidget(etiquette("Téléphone :"), 1, 2);
    g->addWidget(champTel, 1, 3);

    g->addWidget(etiquette("Email :"), 2, 0);
    g->addWidget(champEmail, 2, 1);
    g->addWidget(etiquette("Rôle :"), 2, 2);
    g->addWidget(champRole, 2, 3);

    g->addWidget(etiquette("Mot de passe :"), 3, 0);
    g->addWidget(champMdp, 3, 1);
    g->addWidget(etiquette("Accès :"), 3, 2);
    g->addWidget(infoAcces, 3, 3);

    g->addWidget(etiquette("Question secrète :"), 4, 0);
    g->addWidget(champQuestion, 4, 1);
    g->addWidget(etiquette("Réponse :"), 4, 2);
    g->addWidget(champReponse, 4, 3);

    g->setColumnMinimumWidth(0, 110);
    g->setColumnMinimumWidth(2, 110);
    g->setColumnStretch(1, 1);
    g->setColumnStretch(3, 1);

    lf->addLayout(g);

    lc->addWidget(carteForm);


    // ========================================================
    // BARRE DE BOUTONS
    // ========================================================

    QFrame *barre = new QFrame();
    barre->setObjectName("carte");

    QHBoxLayout *lb = new QHBoxLayout(barre);
    lb->setContentsMargins(12, 8, 12, 8);
    lb->setSpacing(8);

    btnAjouter = new QPushButton("＋  Ajouter");
    btnAjouter->setObjectName("btnPrimaire");

    btnModifier = new QPushButton("✎  Modifier");
    btnModifier->setObjectName("btnSecondaire");

    btnSupprimer = new QPushButton("🗑  Supprimer");
    btnSupprimer->setObjectName("btnDanger");

    btnVider = new QPushButton("↻  Vider");
    btnVider->setObjectName("btnSecondaire");

    QLabel *labelTri = new QLabel("⇅  Trier par");

    tri = new QComboBox();
    tri->addItem("ID");
    tri->addItem("Nom");
    tri->addItem("Prénom");
    tri->addItem("Rôle");
    tri->addItem("Email");
    tri->setMinimumWidth(110);

    btnTrier = new QPushButton("Trier");
    btnTrier->setObjectName("btnSecondaire");

    recherche = new QLineEdit();
    recherche->setPlaceholderText("Rechercher par ID ou nom...");
    recherche->setMinimumWidth(170);

    btnRechercher = new QPushButton("🔍");
    btnRechercher->setObjectName("btnSecondaire");

    btnExporter = new QPushButton("📄  Exporter en PDF");
    btnExporter->setObjectName("btnSecondaire");

    lb->addWidget(btnAjouter);
    lb->addWidget(btnModifier);
    lb->addWidget(btnSupprimer);
    lb->addWidget(btnVider);
    lb->addStretch();
    lb->addWidget(labelTri);
    lb->addWidget(tri);
    lb->addWidget(btnTrier);
    lb->addWidget(recherche);
    lb->addWidget(btnRechercher);
    lb->addWidget(btnExporter);

    lc->addWidget(barre);


    // ========================================================
    // LISTE (à gauche) + STATISTIQUES (à droite)
    // ========================================================

    QHBoxLayout *milieu = new QHBoxLayout();
    milieu->setSpacing(12);


    // ----- Liste -----
    QFrame *carteListe = new QFrame();
    carteListe->setObjectName("carte");

    QVBoxLayout *lt = new QVBoxLayout(carteListe);
    lt->setContentsMargins(14, 10, 14, 8);
    lt->setSpacing(6);

    QLabel *titreListe = new QLabel("📋  Liste des utilisateurs");
    titreListe->setObjectName("titreCarte");

    QLabel *aide = new QLabel("Sélectionnez une ligne pour modifier les informations");
    aide->setObjectName("petit");

    QHBoxLayout *enteteListe = new QHBoxLayout();
    enteteListe->addWidget(titreListe);
    enteteListe->addStretch();
    enteteListe->addWidget(aide);

    table = new QTableWidget();
    table->setColumnCount(7);
    table->setMinimumHeight(120);

    QStringList colonnes;
    colonnes << "ID" << "Nom" << "Prénom" << "Téléphone"
             << "Rôle" << "Email" << "Accès";
    table->setHorizontalHeaderLabels(colonnes);

    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->setFocusPolicy(Qt::NoFocus);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setDefaultSectionSize(44);
    table->verticalHeader()->setVisible(false);

    labelNombre = new QLabel("0 utilisateur(s) trouvé(s)");
    labelNombre->setObjectName("petit");

    lt->addLayout(enteteListe);
    lt->addWidget(table);
    lt->addWidget(labelNombre);

    milieu->addWidget(carteListe, 1);


    // ----- Colonne de droite -----
    QVBoxLayout *colDroite = new QVBoxLayout();
    colDroite->setSpacing(10);

    // Carte statistiques (donut à gauche, légende à droite)
    QFrame *carteStats = new QFrame();
    carteStats->setObjectName("carteStats");
    carteStats->setFixedWidth(430);

    QVBoxLayout *ls = new QVBoxLayout(carteStats);
    ls->setContentsMargins(16, 12, 16, 12);
    ls->setSpacing(6);

    QLabel *titreStats = new QLabel("📊  Statistiques des utilisateurs");
    titreStats->setObjectName("titreCarte");

    donut = new DonutStats();
    donut->setFixedSize(170, 170);

    legendeStats = new QLabel();
    legendeStats->setObjectName("legende");
    legendeStats->setWordWrap(true);

    QHBoxLayout *lstats = new QHBoxLayout();
    lstats->setSpacing(12);
    lstats->addWidget(donut);
    lstats->addWidget(legendeStats, 1);

    ls->addWidget(titreStats);
    ls->addLayout(lstats);

    // Carte activité récente
    QFrame *carteActivite = new QFrame();
    carteActivite->setObjectName("carteNuit");
    carteActivite->setFixedWidth(430);

    QVBoxLayout *la = new QVBoxLayout(carteActivite);
    la->setContentsMargins(16, 12, 16, 12);
    la->setSpacing(6);

    QLabel *titreActivite = new QLabel("🕒  Activité récente");
    titreActivite->setObjectName("titreCarte");

    labelActivite = new QLabel("Aucune activité pour le moment.");
    labelActivite->setObjectName("legende");
    labelActivite->setWordWrap(true);
    labelActivite->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    la->addWidget(titreActivite);
    la->addWidget(labelActivite);

    colDroite->addWidget(carteStats);
    colDroite->addWidget(carteActivite);
    colDroite->addStretch();

    milieu->addLayout(colDroite);

    lc->addLayout(milieu, 1);

    ld->addWidget(corps, 1);
    principal->addWidget(droite, 1);


    // ========================================================
    // CONNEXIONS
    // ========================================================

    connect(btnAjouter, SIGNAL(clicked()), this, SLOT(ajouterUtilisateur()));
    connect(btnModifier, SIGNAL(clicked()), this, SLOT(modifierUtilisateur()));
    connect(btnSupprimer, SIGNAL(clicked()), this, SLOT(supprimerUtilisateur()));
    connect(btnVider, SIGNAL(clicked()), this, SLOT(viderFormulaire()));
    connect(btnTrier, SIGNAL(clicked()), this, SLOT(trierUtilisateurs()));
    connect(btnRechercher, SIGNAL(clicked()), this, SLOT(rechercherUtilisateur()));
    connect(btnExporter, SIGNAL(clicked()), this, SLOT(exporterPDF()));

    connect(recherche, SIGNAL(textChanged(QString)), this, SLOT(rechercherUtilisateur()));
    connect(champRole, SIGNAL(currentIndexChanged(int)), this, SLOT(majAccesFormulaire()));
    connect(table, SIGNAL(itemSelectionChanged()), this, SLOT(chargerSelection()));


    // ========================================================
    // STYLE
    // ========================================================

    // Ombres legeres sous les cartes
    const QList<QFrame *> cartes = { carteForm, barre, carteListe, carteStats, carteActivite };
    for (QFrame *c : cartes)
    {
        QGraphicsDropShadowEffect *ombre = new QGraphicsDropShadowEffect(c);
        ombre->setBlurRadius(28);
        ombre->setOffset(0, 6);
        ombre->setColor(QColor(27, 42, 65, 28));
        c->setGraphicsEffect(ombre);
    }

    centralWidget->setStyleSheet(
        // Menu
        "QFrame#menu { background: #1B488C; }"
        "QLabel#logoSoleil { color: #FBBF24; font-size: 40px; }"
        "QLabel#logoTexte { color: white; font-size: 16px; font-weight: bold; }"
        "QFrame#menu QPushButton { color: white; background: transparent; border: none;"
        "text-align: left; padding: 12px 16px; font-size: 14px; border-radius: 6px; }"
        "QFrame#menu QPushButton:hover { background: #2A5FAE; }"
        "QFrame#menu QPushButton:checked { background: #2F7BD3; font-weight: bold; }"

        // En-tête
        "QFrame#entete { background: #FFFFFF; }"
        "QLabel#titrePage { color: #1B2A41; font-size: 24px; font-weight: bold; }"
        "QLabel#sousTitre { color: #8A99AD; font-size: 12px; }"
        "QLabel#enteteInfo { color: #1B2A41; font-size: 12px; background: #F5F8FA;"
        "border-radius: 14px; padding: 9px 14px; }"
        "QPushButton#btnDeconnexion { background: #FFF1E6; color: #D9661A;"
        "border: none; border-radius: 14px; padding: 9px 16px; font-weight: bold; }"
        "QPushButton#btnDeconnexion:hover { background: #FFE3CC; }"
        "QPushButton#btnDeconnexion:pressed { background: #FFD3AD; }"

        // Corps et cartes
        "QFrame#corps { background: #FFFFFF; }"
        "QFrame#carte { background: white; border: 1px solid #EDF1F5; border-radius: 18px; }"
        "QFrame#carteStats { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "stop:0 #E3F5F8, stop:1 #FFF3E0); border: none; border-radius: 18px; }"
        "QFrame#carteNuit { background: #1B2A41; border: none; border-radius: 18px; }"
        "QFrame#carteNuit QLabel { color: white; background: transparent; }"
        "QLabel#titreCarte { font-size: 15px; font-weight: bold; color: #1B2A41; }"
        "QLabel#texteCarte { font-size: 13px; color: #334155; }"
        "QLabel#petit { font-size: 12px; color: #64748B; }"
        "QLabel#legende { font-size: 12px; color: #334155; }"
        "QLabel#labelChamp { font-size: 13px; color: #334155; }"

        // Boutons
        "QPushButton#btnPrimaire { background: #1FA7B8; color: white; border: none;"
        "border-radius: 12px; padding: 9px 16px; font-size: 13px; font-weight: bold; }"
        "QPushButton#btnPrimaire:hover { background: #178C9B; }"
        "QPushButton#btnPrimaire:pressed { background: #11707D; }"
        "QPushButton#btnSecondaire { background: #F5F8FA; color: #1B2A41;"
        "border: none; border-radius: 12px; padding: 9px 13px; font-size: 13px; }"
        "QPushButton#btnSecondaire:hover { background: #E3F5F8; }"
        "QPushButton#btnSecondaire:pressed { background: #CDECF1; }"
        "QPushButton#btnDanger { background: #FDEEEE; color: #D64545;"
        "border: none; border-radius: 12px; padding: 9px 13px; font-size: 13px; }"
        "QPushButton#btnDanger:hover { background: #FBDDDD; }"
        "QPushButton#btnDanger:pressed { background: #F7C8C8; }"

        // Champs
        "QLineEdit, QComboBox { border: 1px solid #E6ECF2; border-radius: 10px;"
        "padding: 5px 10px; background: #F7FAFC; color: #1B2A41; min-height: 22px; }"
        "QLineEdit:focus, QComboBox:focus { border: 1px solid #1FA7B8; background: white; }"
        "QLineEdit:disabled { background: #EEF2F6; color: #94A3B8; }"

        // Tableau
        "QTableWidget { border: none; background: white; font-size: 13px; color: #1B2A41; }"
        "QTableWidget::item { border-bottom: 1px solid #F0F3F7; padding: 6px; }"
        "QTableWidget::item:selected { background: #DCF2F5; color: #1B2A41; }"
        "QHeaderView::section { background: white; color: #8A99AD;"
        "font-weight: bold; padding: 8px; border: none; border-bottom: 2px solid #E3F5F8; }"
        );
}


// ============================================================
// ACCUEIL : CONNEXION + MOT DE PASSE OUBLIE
// ============================================================

void Gutilisateur::construireLogin()
{
    pageLogin = new QFrame();
    pageLogin->setObjectName("pageLogin");

    QVBoxLayout *lp = new QVBoxLayout(pageLogin);
    lp->setAlignment(Qt::AlignCenter);

    QFrame *carte = new QFrame();
    carte->setObjectName("carteLogin");
    carte->setFixedWidth(440);

    QVBoxLayout *lcarte = new QVBoxLayout(carte);
    lcarte->setContentsMargins(35, 30, 35, 30);
    lcarte->setSpacing(12);

    QLabel *logo = new QLabel("☁  Gestion des données météorologiques");
    logo->setObjectName("logoLogin");
    logo->setAlignment(Qt::AlignCenter);
    logo->setWordWrap(true);

    pileLogin = new QStackedWidget();

    lcarte->addWidget(logo);
    lcarte->addWidget(pileLogin);
    lp->addWidget(carte);

    auto titreVue = [](const QString &t) -> QLabel *
    {
        QLabel *l = new QLabel(t);
        l->setObjectName("titreLogin");
        return l;
    };

    auto sousVue = [](const QString &t) -> QLabel *
    {
        QLabel *l = new QLabel(t);
        l->setObjectName("sousLogin");
        l->setWordWrap(true);
        return l;
    };

    auto lien = [](const QString &t) -> QPushButton *
    {
        QPushButton *b = new QPushButton(t);
        b->setObjectName("lien");
        b->setCursor(Qt::PointingHandCursor);
        return b;
    };


    // ---------- Vue 0 : connexion ----------
    QWidget *vue0 = new QWidget();
    QVBoxLayout *l0 = new QVBoxLayout(vue0);
    l0->setContentsMargins(0, 8, 0, 0);
    l0->setSpacing(10);

    loginEmail = new QLineEdit();
    loginEmail->setPlaceholderText("✉  Email");

    loginMdp = new QLineEdit();
    loginMdp->setEchoMode(QLineEdit::Password);
    loginMdp->setPlaceholderText("🔒  Mot de passe");

    QCheckBox *afficherMdp = new QCheckBox("Afficher le mot de passe");

    loginErreur = new QLabel();
    loginErreur->setWordWrap(true);

    btnConnexion = new QPushButton("Se connecter");
    btnConnexion->setObjectName("btnLogin");

    QPushButton *btnOublie = lien("Mot de passe oublié ?");

    l0->addWidget(titreVue("Connexion"));
    l0->addWidget(sousVue("Accès réservé aux administrateurs et aux responsables RH"));
    l0->addSpacing(6);
    l0->addWidget(loginEmail);
    l0->addWidget(loginMdp);
    l0->addWidget(afficherMdp);
    l0->addWidget(loginErreur);
    l0->addWidget(btnConnexion);
    l0->addWidget(btnOublie, 0, Qt::AlignCenter);

    pileLogin->addWidget(vue0);


    // ---------- Vue 1 : mot de passe oublié (question secrète) ----------
    QWidget *vue1 = new QWidget();
    QVBoxLayout *l1 = new QVBoxLayout(vue1);
    l1->setContentsMargins(0, 8, 0, 0);
    l1->setSpacing(10);

    recupContact = new QLineEdit();
    recupContact->setPlaceholderText("✉  Votre adresse email");

    recupInfo1 = new QLabel();
    recupInfo1->setWordWrap(true);

    QPushButton *btnContinuer = new QPushButton("Continuer");
    btnContinuer->setObjectName("btnLogin");

    QPushButton *retour1 = lien("←  Retour à la connexion");

    l1->addWidget(titreVue("Mot de passe oublié"));
    l1->addWidget(sousVue("Saisissez votre email pour afficher votre question secrète"));
    l1->addSpacing(6);
    l1->addWidget(recupContact);
    l1->addWidget(recupInfo1);
    l1->addWidget(btnContinuer);
    l1->addWidget(retour1, 0, Qt::AlignCenter);

    pileLogin->addWidget(vue1);


    // ---------- Vue 2 : question secrète + nouveau mot de passe ----------
    QWidget *vue2 = new QWidget();
    QVBoxLayout *l2 = new QVBoxLayout(vue2);
    l2->setContentsMargins(0, 8, 0, 0);
    l2->setSpacing(10);

    recupQuestion = new QLabel();
    recupQuestion->setObjectName("questionLogin");
    recupQuestion->setWordWrap(true);
    recupReponse = new QLineEdit();
    recupReponse->setPlaceholderText("💬  Votre réponse");

    recupNouveau = new QLineEdit();
    recupNouveau->setEchoMode(QLineEdit::Password);
    recupNouveau->setPlaceholderText("🔒  Nouveau mot de passe");

    recupConfirm = new QLineEdit();
    recupConfirm->setEchoMode(QLineEdit::Password);
    recupConfirm->setPlaceholderText("🔒  Confirmer le mot de passe");

    recupInfo2 = new QLabel();
    recupInfo2->setWordWrap(true);

    QPushButton *btnReset = new QPushButton("Réinitialiser le mot de passe");
    btnReset->setObjectName("btnLogin");

    QPushButton *retour2 = lien("←  Retour à la connexion");

    l2->addWidget(titreVue("Question secrète"));
    l2->addWidget(sousVue("Répondez à votre question, puis choisissez un nouveau mot de passe"));
    l2->addSpacing(6);
    l2->addWidget(recupQuestion);
    l2->addWidget(recupReponse);
    l2->addWidget(recupNouveau);
    l2->addWidget(recupConfirm);
    l2->addWidget(recupInfo2);
    l2->addWidget(btnReset);
    l2->addWidget(retour2, 0, Qt::AlignCenter);

    pileLogin->addWidget(vue2);


    // ---------- Connexions ----------
    connect(btnConnexion, SIGNAL(clicked()), this, SLOT(seConnecter()));
    connect(loginEmail, SIGNAL(returnPressed()), this, SLOT(seConnecter()));
    connect(loginMdp, SIGNAL(returnPressed()), this, SLOT(seConnecter()));
    connect(btnOublie, SIGNAL(clicked()), this, SLOT(ouvrirRecuperation()));
    connect(retour1, SIGNAL(clicked()), this, SLOT(retourConnexion()));
    connect(retour2, SIGNAL(clicked()), this, SLOT(retourConnexion()));
    connect(btnContinuer, SIGNAL(clicked()), this, SLOT(afficherQuestion()));
    connect(recupContact, SIGNAL(returnPressed()), this, SLOT(afficherQuestion()));
    connect(recupReponse, SIGNAL(returnPressed()), this, SLOT(reinitialiserMdp()));
    connect(btnReset, SIGNAL(clicked()), this, SLOT(reinitialiserMdp()));

    connect(afficherMdp, &QCheckBox::toggled, [this](bool on)
            {
                loginMdp->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
            });


    // ---------- Style ----------
    pageLogin->setStyleSheet(
        "QFrame#pageLogin { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "stop:0 #BFE8EF, stop:1 #FBE3CF); }"
        "QFrame#carteLogin { background: white; border-radius: 24px; }"
        "QLabel#logoLogin { color: #117A8A; font-size: 15px; font-weight: bold; }"
        "QLabel#titreLogin { color: #1E293B; font-size: 24px; font-weight: bold; }"
        "QLabel#sousLogin { color: #64748B; font-size: 13px; }"
        "QLabel#questionLogin { color: #1E293B; font-size: 14px; font-weight: bold;"
        "background: #EFF6FF; border-radius: 8px; padding: 10px; }"
        "QLineEdit { border: 1px solid #CBD5E1; border-radius: 8px; padding: 11px;"
        "background: white; color: #1E293B; font-size: 14px; }"
        "QLineEdit:focus { border: 1px solid #1FA7B8; }"
        "QRadioButton, QCheckBox { color: #1E293B; font-size: 13px; }"
        "QPushButton#btnLogin { background: #1FA7B8; color: white; border: none;"
        "border-radius: 12px; padding: 12px; font-weight: bold; font-size: 14px; }"
        "QPushButton#btnLogin:hover { background: #178C9B; }"
        "QPushButton#btnLogin:disabled { background: #A6DCE4; }"
        "QPushButton#lien { background: transparent; border: none;"
        "color: #117A8A; font-size: 13px; padding: 4px; }"
        "QPushButton#lien:hover { text-decoration: underline; }"
        );

    pile->addWidget(pageLogin);   // page 0
}

void Gutilisateur::seConnecter()
{
    if (!btnConnexion->isEnabled())
        return;

    QString email = loginEmail->text().trimmed();
    QString mdp = loginMdp->text();

    loginErreur->setStyleSheet("color: #DC2626; font-weight: bold;");

    if (email.isEmpty() || mdp.isEmpty())
    {
        loginErreur->setText("⚠  Saisissez votre email et votre mot de passe.");
        return;
    }

#if LOGIN_DEMO_ACTIF
    // Compte de démonstration : fonctionne même sans rôle dans la base
    if (email.compare(QString(LOGIN_DEMO_EMAIL), Qt::CaseInsensitive) == 0
        && mdp == QString(LOGIN_DEMO_MDP))
    {
        utilisateurConnecte = -2;   // aucun vrai utilisateur n'a cet ID
        loginEchecs = 0;

        labelConnecte->setText("👤  Administrateur (démo)");

        enregistrerAction("Connexion : compte démo");

        loginEmail->clear();
        loginMdp->clear();
        loginErreur->clear();

        pile->setCurrentIndex(1);
        emit loginSucceeded();
        return;
    }
#endif

    for (int i = 0; i < utilisateurs.size(); i++)
    {
        const Utilisateur &u = utilisateurs.at(i);

        if (aAcces(u.getRole())
            && !u.getMdp().isEmpty()
            && u.getEmail().compare(email, Qt::CaseInsensitive) == 0
            && u.getMdp() == hacher(mdp))
        {
            utilisateurConnecte = u.getId();
            loginEchecs = 0;

            labelConnecte->setText("👤  " + u.getPrenom() + " " + u.getNom() + "  ·  " + u.getRole());

            enregistrerAction("Connexion : " + u.getEmail());

            loginEmail->clear();
            loginMdp->clear();
            loginErreur->clear();

            pile->setCurrentIndex(1);

            // Prévient la fenêtre principale : le menu peut être débloqué
            emit loginSucceeded();
            return;
        }
    }

    loginEchecs++;
    loginMdp->clear();

    if (loginEchecs >= 5)
    {
        btnConnexion->setEnabled(false);
        loginErreur->setText("⚠  Trop de tentatives. Réessayez dans 30 secondes.");

        QTimer::singleShot(30000, this, [this]()
                           {
                               btnConnexion->setEnabled(true);
                               loginEchecs = 0;
                               loginErreur->clear();
                           });

        return;
    }

    loginErreur->setText("⚠  Email ou mot de passe incorrect.");
}

void Gutilisateur::deconnecter()
{
    enregistrerAction("Déconnexion : ID " + QString::number(utilisateurConnecte));

    utilisateurConnecte = -1;
    loginEchecs = 0;

    recherche->clear();
    viderFormulaire();
    retourConnexion();

    pile->setCurrentIndex(0);

    // Prévient la fenêtre principale : le menu doit être verrouillé
    emit loggedOut();
}

void Gutilisateur::ouvrirRecuperation()
{
    recupContact->clear();
    recupInfo1->clear();

    pileLogin->setCurrentIndex(1);
}

void Gutilisateur::retourConnexion()
{
    recupContact->clear();
    recupQuestion->clear();
    recupReponse->clear();
    recupNouveau->clear();
    recupConfirm->clear();
    recupInfo1->clear();
    recupInfo2->clear();

    recupId = -1;

    loginMdp->clear();
    loginErreur->clear();

    pileLogin->setCurrentIndex(0);
}

void Gutilisateur::afficherQuestion()
{
    const QString email = recupContact->text().trimmed();

    recupInfo1->setStyleSheet("color: #DC2626; font-weight: bold;");

    if (recupBloqueJusqua.isValid() && QDateTime::currentDateTime() < recupBloqueJusqua)
    {
        const int remaining = QDateTime::currentDateTime().secsTo(recupBloqueJusqua);
        recupInfo1->setText(QString("⚠  Trop d'essais. Réessayez dans %1 secondes.").arg(remaining));
        return;
    }

    if (email.isEmpty())
    {
        recupInfo1->setText("⚠  Saisissez votre adresse email.");
        return;
    }

    // Relire Oracle pour éviter d'utiliser une question secrète obsolète en mémoire.
    QString errBd;
    const QList<Utilisateur> frais = Utilisateur::afficher(&errBd);
    if (!errBd.isEmpty())
    {
        recupInfo1->setText("⚠  Impossible de vérifier ce compte dans la base de données.");
        return;
    }
    utilisateurs = frais;
    trierUtilisateurs();

    int index = -1;

    for (int i = 0; i < utilisateurs.size(); i++)
    {
        const Utilisateur &u = utilisateurs.at(i);

        if (u.getEmail().compare(email, Qt::CaseInsensitive) == 0)
        {
            index = i;
            break;
        }
    }

    if (index == -1)
    {
        recupInfo1->setText("⚠  Aucun compte ne correspond à cet email.");
        return;
    }

    const Utilisateur &u = utilisateurs.at(index);
    if (u.getQuestionSecrete().isEmpty() || u.getReponseSecrete().isEmpty())
    {
        recupInfo1->setText("⚠  Aucune question secrète n'est définie pour ce compte. Contactez un administrateur.");
        return;
    }

    recupId = u.getId();
    recupEssais = 0;
    recupQuestion->setText(u.getQuestionSecrete());
    recupReponse->clear();
    recupNouveau->clear();
    recupConfirm->clear();
    recupInfo2->clear();

    pileLogin->setCurrentIndex(2);
}

void Gutilisateur::reinitialiserMdp()
{
    recupInfo2->setStyleSheet("color: #DC2626; font-weight: bold;");

    int index = trouverUtilisateur(recupId);

    if (index == -1)
    {
        retourConnexion();
        return;
    }

    if (recupReponse->text().simplified().isEmpty())
    {
        recupInfo2->setText("⚠  Saisissez votre réponse.");
        return;
    }

    if (hacherReponse(recupReponse->text()) != utilisateurs.at(index).getReponseSecrete().trimmed())
    {
        recupEssais++;

        if (recupEssais >= 3)
        {
            recupId = -1;
            recupBloqueJusqua = QDateTime::currentDateTime().addSecs(30);
            recupReponse->clear();
            pileLogin->setCurrentIndex(1);
            recupInfo1->setStyleSheet("color: #DC2626; font-weight: bold;");
            recupInfo1->setText("⚠  Trop d'essais. Réessayez dans 30 secondes.");
            return;
        }

        recupInfo2->setText(QString("⚠  Mauvaise réponse (%1/3).").arg(recupEssais));
        return;
    }

    QString nouveau = recupNouveau->text();

    if (nouveau.length() < 4)
    {
        recupInfo2->setText("⚠  Le mot de passe doit contenir au moins 4 caractères.");
        return;
    }

    if (nouveau != recupConfirm->text())
    {
        recupInfo2->setText("⚠  Les deux mots de passe ne sont pas identiques.");
        return;
    }

    // Enregistrement en base de données
    QString ancienMdp = utilisateurs.at(index).getMdp();
    utilisateurs[index].setMdp(hacher(nouveau));

    QString err;
    if (!utilisateurs[index].modifier(&err))
    {
        utilisateurs[index].setMdp(ancienMdp);   // on annule le changement en mémoire
        recupInfo2->setText("⚠  Erreur base de données : " + err);
        return;
    }

    enregistrerAction("Réinitialisation du mot de passe, utilisateur ID "
                      + QString::number(recupId));

    retourConnexion();

    loginErreur->setStyleSheet("color: #16A34A; font-weight: bold;");
    loginErreur->setText("✔  Mot de passe réinitialisé. Vous pouvez vous connecter.");
}

QString Gutilisateur::hacher(const QString &mdp)
{
    return QString(QCryptographicHash::hash(mdp.toUtf8(),
                                            QCryptographicHash::Sha256).toHex());
}

QString Gutilisateur::hacherReponse(const QString &reponse)
{
    return hacher(reponse.simplified().toLower());
}


// ============================================================
// TABLEAU
// ============================================================

void Gutilisateur::remplirTableau()
{
    table->setRowCount(0);

    for (int i = 0; i < utilisateurs.size(); i++)
    {
        const Utilisateur &u = utilisateurs.at(i);

        table->insertRow(i);

        table->setItem(i, 0, new QTableWidgetItem(QString::number(u.getId())));
        table->setItem(i, 1, new QTableWidgetItem(u.getNom()));
        table->setItem(i, 2, new QTableWidgetItem(u.getPrenom()));
        table->setItem(i, 3, new QTableWidgetItem(u.getTel()));
        table->setItem(i, 4, new QTableWidgetItem(u.getRole()));
        table->setItem(i, 5, new QTableWidgetItem(u.getEmail()));

        QTableWidgetItem *itemAcces =
            new QTableWidgetItem(aAcces(u.getRole()) ? "Oui" : "Non");
        itemAcces->setForeground(QColor(aAcces(u.getRole()) ? 0x16A34A : 0x94A3B8));
        table->setItem(i, 6, itemAcces);
    }

    // Garde la ligne en cours de modification sélectionnée (sans recharger le formulaire)
    if (idEnEdition != -1)
    {
        int index = trouverUtilisateur(idEnEdition);

        if (index != -1)
        {
            table->blockSignals(true);
            table->selectRow(index);
            table->blockSignals(false);
        }
    }

    rechercherUtilisateur();
}


// ============================================================
// STATISTIQUES
// ============================================================

void Gutilisateur::mettreAJourStatistiques()
{
    int total = utilisateurs.size();
    int avecAcces = 0;

    QList<int> valeurs;
    QString legende;

    for (int r = 0; r < rolesDisponibles.size(); r++)
    {
        int n = 0;

        for (int i = 0; i < utilisateurs.size(); i++)
        {
            if (utilisateurs.at(i).getRole() == rolesDisponibles.at(r))
                n++;
        }

        if (n == 0)
            continue;

        int pct = (total > 0) ? n * 100 / total : 0;
        QString couleur = DonutStats::couleur(valeurs.size()).name();

        legende += QString("<span style='color:%1;'>●</span>&nbsp; %2 &nbsp;<b>%3</b> (%4%)<br>")
                       .arg(couleur)
                       .arg(rolesDisponibles.at(r))
                       .arg(n)
                       .arg(pct);

        valeurs.append(n);

        if (aAcces(rolesDisponibles.at(r)))
            avecAcces += n;
    }

    legende += QString("<br>🔑 Avec accès : <b>%1</b> &nbsp;|&nbsp; Sans accès : <b>%2</b>")
                   .arg(avecAcces)
                   .arg(total - avecAcces);

    donut->setValeurs(valeurs);
    legendeStats->setText(legende);
}


// ============================================================
// FORMULAIRE
// ============================================================

void Gutilisateur::afficherMessage(const QString &texte, bool estErreur)
{
    if (estErreur)
        erreur->setStyleSheet("color: #DC2626; font-weight: bold;");
    else
        erreur->setStyleSheet("color: #16A34A; font-weight: bold;");

    erreur->setText(texte);
}

void Gutilisateur::majAccesFormulaire()
{
    bool acces = aAcces(champRole->currentText());

    champMdp->setEnabled(acces);

    if (acces)
    {
        infoAcces->setText("🔑 Ce rôle a accès à l'application");
    }
    else
    {
        infoAcces->setText("Ce rôle n'a pas accès à l'application");
        champMdp->clear();
    }
}

void Gutilisateur::viderFormulaire()
{
    idEnEdition = -1;

    // ID proposé : le plus grand ID existant + 1
    int prochain = 1;
    for (int i = 0; i < utilisateurs.size(); i++)
    {
        if (utilisateurs.at(i).getId() >= prochain)
            prochain = utilisateurs.at(i).getId() + 1;
    }

    champId->clear();
    champId->setEnabled(true);
    champId->setPlaceholderText("Généré automatiquement si vide (ex. "
                                + QString::number(prochain) + ")");

    champNom->clear();
    champPrenom->clear();
    champTel->clear();
    champEmail->clear();
    champMdp->clear();
    champMdp->setPlaceholderText("Obligatoire pour les rôles avec accès");
    champQuestion->setCurrentIndex(0);
    champReponse->clear();
    champReponse->setPlaceholderText("Obligatoire pour les nouveaux comptes");
    champRole->setCurrentIndex(0);

    erreur->clear();

    majAccesFormulaire();
    table->clearSelection();
}

void Gutilisateur::chargerPourModification(int id)
{
    int index = trouverUtilisateur(id);
    if (index == -1)
        return;

    const Utilisateur &u = utilisateurs.at(index);

    idEnEdition = id;

    champId->setText(QString::number(u.getId()));
    champId->setEnabled(false);

    champNom->setText(u.getNom());
    champPrenom->setText(u.getPrenom());
    champTel->setText(u.getTel());
    champEmail->setText(u.getEmail());
    champRole->setCurrentIndex(qMax(0, rolesDisponibles.indexOf(u.getRole())));

    champMdp->clear();
    champMdp->setPlaceholderText(u.getMdp().isEmpty() ? "Obligatoire pour les rôles avec accès"
                                                      : "Laisser vide pour conserver");
    const int questionIndex = champQuestion->findText(u.getQuestionSecrete());
    champQuestion->setCurrentIndex(questionIndex >= 0 ? questionIndex : 0);
    champReponse->clear();
    champReponse->setPlaceholderText(u.getReponseSecrete().isEmpty()
                                         ? "Réponse à la question secrète"
                                         : "Laisser vide pour conserver");
    erreur->clear();

    majAccesFormulaire();
}

void Gutilisateur::chargerSelection()
{
    int id = idSelectionne();

    if (id != -1)
        chargerPourModification(id);
}

// Vérifie le formulaire et remplit u. Retourne false (et affiche l'erreur) si invalide.
bool Gutilisateur::lireFormulaire(Utilisateur &u, bool edition)
{
    QString idTexte = champId->text().trimmed();
    QString nom = champNom->text().trimmed();
    QString prenom = champPrenom->text().trimmed();
    QString tel = champTel->text().trimmed();
    QString email = champEmail->text().trimmed();
    QString role = champRole->currentText();
    QString mdp = champMdp->text();
    QString question = champQuestion->currentText();
    QString reponse = champReponse->text().simplified();

    bool acces = aAcces(role);
    bool garderMdp = edition && !u.getMdp().isEmpty();
    bool garderReponse = edition && !u.getReponseSecrete().isEmpty();
    bool memeQuestion = (question == u.getQuestionSecrete());

    int id = idEnEdition;

    if (!edition)
    {
        if (idTexte.isEmpty())
        {
            id = 1;
            for (int i = 0; i < utilisateurs.size(); i++)
            {
                if (utilisateurs.at(i).getId() >= id)
                    id = utilisateurs.at(i).getId() + 1;
            }
        }
        else
        {
            bool ok = false;
            id = idTexte.toInt(&ok);

            if (!ok || id < 1)
            {
                afficherMessage("⚠  L'ID doit être un nombre positif.", true);
                return false;
            }
        }

        if (trouverUtilisateur(id) != -1)
        {
            afficherMessage("⚠  Cet ID existe déjà. Utilisez « Modifier » ou « Vider ».", true);
            return false;
        }
    }

    if (nom.isEmpty() || prenom.isEmpty())
    {
        afficherMessage("⚠  Le nom et le prénom sont obligatoires.", true);
        return false;
    }

    // Autorise les lettres Unicode, espaces, traits d'union et apostrophes.
    const auto nomValide = [](const QString &texte) {
        if (texte.size() < 2)
            return false;
        for (const QChar caractere : texte)
            if (!caractere.isLetter() && caractere != QLatin1Char(' ')
                && caractere != QLatin1Char('-') && caractere != QLatin1Char('\''))
                return false;
        return true;
    };
    if (!nomValide(nom))
    {
        afficherMessage("⚠  Le nom doit contenir uniquement des lettres (2 minimum).", true);
        return false;
    }
    if (!nomValide(prenom))
    {
        afficherMessage("⚠  Le prénom doit contenir uniquement des lettres (2 minimum).", true);
        return false;
    }

    bool telOk = (tel.length() == 8);
    for (int i = 0; i < tel.length(); i++)
    {
        if (!tel.at(i).isDigit())
            telOk = false;
    }

    if (!telOk)
    {
        afficherMessage("⚠  Le téléphone doit contenir exactement 8 chiffres.", true);
        return false;
    }

    int arobase = email.indexOf('@');
    bool emailOk = arobase > 0
                   && email.indexOf('.', arobase) > arobase + 1
                   && !email.endsWith('.');

    if (!emailOk)
    {
        afficherMessage("⚠  L'adresse email n'est pas valide.", true);
        return false;
    }

    if (acces && mdp.isEmpty() && !garderMdp)
    {
        afficherMessage("⚠  Un mot de passe est obligatoire pour ce rôle.", true);
        return false;
    }

    if (acces && !mdp.isEmpty() && mdp.length() < 4)
    {
        afficherMessage("⚠  Le mot de passe doit contenir au moins 4 caractères.", true);
        return false;
    }

    if (reponse.isEmpty() && !edition)
    {
        afficherMessage("⚠  Choisissez une question secrète et saisissez la réponse.", true);
        return false;
    }
    if (reponse.isEmpty() && garderReponse && !memeQuestion)
    {
        afficherMessage("⚠  Pour changer la question secrète, saisissez aussi une nouvelle réponse.", true);
        return false;
    }
    if (!reponse.isEmpty() && reponse.length() < 2)
    {
        afficherMessage("⚠  La réponse secrète doit contenir au moins 2 caractères.", true);
        return false;
    }

    u.setId(id);
    u.setNom(nom);
    u.setPrenom(prenom);
    u.setTel(tel);
    u.setEmail(email);
    u.setRole(role);

    if (!acces)
        u.setMdp(QString());
    else if (!mdp.isEmpty())
        u.setMdp(hacher(mdp));

    if (!reponse.isEmpty())
    {
        u.setQuestionSecrete(question);
        u.setReponseSecrete(hacherReponse(reponse));
    }

    return true;
}


// ============================================================
// AJOUTER / MODIFIER / SUPPRIMER  (avec la base de données)
// ============================================================

void Gutilisateur::ajouterUtilisateur()
{
    Utilisateur u;

    if (!lireFormulaire(u, false))
        return;

    QString err;
    if (!u.ajouter(&err))
    {
        afficherMessage("⚠  Échec de l'ajout : " + err, true);
        return;
    }

    utilisateurs.append(u);

    enregistrerAction("Ajout utilisateur ID " + QString::number(u.getId()));

    trierUtilisateurs();
    mettreAJourStatistiques();
    viderFormulaire();

    afficherMessage("✔  Utilisateur ajouté avec succès.", false);
}

void Gutilisateur::modifierUtilisateur()
{
    if (idEnEdition == -1)
    {
        QMessageBox::information(this, "Information",
                                 "Sélectionnez d'abord une ligne dans la liste.");
        return;
    }

    int index = trouverUtilisateur(idEnEdition);

    if (index == -1)
    {
        viderFormulaire();
        return;
    }

    Utilisateur u = utilisateurs.at(index);

    if (!lireFormulaire(u, true))
        return;

    QString err;
    if (!u.modifier(&err))
    {
        afficherMessage("⚠  Échec de la modification : " + err, true);
        return;
    }

    utilisateurs[index] = u;

    enregistrerAction("Modification utilisateur ID " + QString::number(u.getId()));

    trierUtilisateurs();
    mettreAJourStatistiques();
    viderFormulaire();

    afficherMessage("✔  Utilisateur modifié avec succès.", false);
}

void Gutilisateur::supprimerUtilisateur()
{
    int id = idSelectionne();

    if (id == -1)
    {
        QMessageBox::information(this, "Information",
                                 "Sélectionnez d'abord une ligne dans la liste.");
        return;
    }

    if (id == utilisateurConnecte)
    {
        QMessageBox::warning(this, "Suppression impossible",
                             "Vous ne pouvez pas supprimer le compte avec lequel vous êtes connecté(e).");
        return;
    }

    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Supprimer",
        "Voulez-vous supprimer cet utilisateur ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep != QMessageBox::Yes)
        return;

    QString err;
    if (!Utilisateur::supprimer(id, &err))
    {
        QMessageBox::critical(this, "Base de données",
                              "Suppression impossible :\n" + err);
        return;
    }

    int index = trouverUtilisateur(id);

    if (index != -1)
        utilisateurs.removeAt(index);

    enregistrerAction("Suppression utilisateur ID " + QString::number(id));

    viderFormulaire();
    remplirTableau();
    mettreAJourStatistiques();

    afficherMessage("✔  Utilisateur supprimé.", false);
}


// ============================================================
// TRI / RECHERCHE
// ============================================================

void Gutilisateur::trierUtilisateurs()
{
    int c = tri->currentIndex();

    std::sort(utilisateurs.begin(), utilisateurs.end(),
              [c](const Utilisateur &a, const Utilisateur &b) -> bool
              {
                  switch (c)
                  {
                  case 1:  return a.getNom().toLower() < b.getNom().toLower();
                  case 2:  return a.getPrenom().toLower() < b.getPrenom().toLower();
                  case 3:  return a.getRole().toLower() < b.getRole().toLower();
                  case 4:  return a.getEmail().toLower() < b.getEmail().toLower();
                  default: return a.getId() < b.getId();
                  }
              });

    remplirTableau();
}

void Gutilisateur::rechercherUtilisateur()
{
    QString texte = recherche->text().trimmed().toLower();
    int visibles = 0;

    for (int i = 0; i < table->rowCount() && i < utilisateurs.size(); i++)
    {
        const Utilisateur &u = utilisateurs.at(i);

        bool trouve = texte.isEmpty()
                      || QString::number(u.getId()).contains(texte)
                      || u.getNom().toLower().contains(texte)
                      || u.getPrenom().toLower().contains(texte)
                      || u.getRole().toLower().contains(texte)
                      || u.getEmail().toLower().contains(texte);

        table->setRowHidden(i, !trouve);

        if (trouve)
            visibles++;
    }

    labelNombre->setText(QString::number(visibles) + " utilisateur(s) trouvé(s)");
}

void Gutilisateur::afficherTous()
{
    recherche->clear();
    remplirTableau();
}


// ============================================================
// OUTILS
// ============================================================

int Gutilisateur::idSelectionne()
{
    QList<QModelIndex> lignes = table->selectionModel()->selectedRows();

    if (lignes.isEmpty())
        return -1;

    int ligne = lignes.first().row();

    if (ligne < 0 || ligne >= utilisateurs.size())
        return -1;

    return utilisateurs.at(ligne).getId();
}

int Gutilisateur::trouverUtilisateur(int id)
{
    for (int i = 0; i < utilisateurs.size(); i++)
    {
        if (utilisateurs.at(i).getId() == id)
            return i;
    }

    return -1;
}

// Seuls l'administrateur et le responsable RH ont accès à l'application
bool Gutilisateur::aAcces(const QString &role)
{
    return role == "Administrateur" || role == "Responsable RH";
}

void Gutilisateur::majHorloge()
{
    QDateTime maintenant = QDateTime::currentDateTime();

    labelDate->setText(maintenant.toString("dd/MM/yyyy"));
    labelHeure->setText(maintenant.toString("HH:mm"));
}

void Gutilisateur::enregistrerAction(const QString &action)
{
    // Journal dans un fichier
    QFile fichier("journal_actions.txt");

    if (fichier.open(QIODevice::Append | QIODevice::Text))
    {
        QTextStream flux(&fichier);

        flux << QDateTime::currentDateTime().toString("dd/MM/yyyy hh:mm:ss")
             << " - " << action << "\n";

        fichier.close();
    }

    // Activité récente (affichée à droite)
    activites.prepend(QDateTime::currentDateTime().toString("HH:mm")
                      + "  —  " + action);

    while (activites.size() > 4)
        activites.removeLast();

    if (labelActivite)
    {
        QString texte;

        for (int i = 0; i < activites.size(); i++)
            texte += "• " + activites.at(i).toHtmlEscaped() + "<br>";

        labelActivite->setText(texte);
    }
}


// ============================================================
// EXPORT PDF
// ============================================================

void Gutilisateur::exporterPDF()
{
    QString chemin = QDir::homePath() + "/utilisateurs.pdf";

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(chemin);

    QTextDocument document;

    QString html;

    html += "<html><head><style>"
            "table { border-collapse: collapse; width: 100%; }"
            "th, td { border: 1px solid black; padding: 6px; }"
            "th { background-color: #eeeeee; }"
            "</style></head><body>";

    html += "<h1>Liste des utilisateurs</h1>";
    html += "<p>Date : " +
            QDateTime::currentDateTime().toString("dd/MM/yyyy hh:mm") +
            "</p>";

    html += "<table><tr>"
            "<th>ID</th><th>Nom</th><th>Prénom</th>"
            "<th>Téléphone</th><th>Rôle</th><th>Accès</th><th>Email</th>"
            "</tr>";

    for (int i = 0; i < utilisateurs.size(); i++)
    {
        const Utilisateur &u = utilisateurs.at(i);

        html += "<tr>";
        html += "<td>" + QString::number(u.getId()) + "</td>";
        html += "<td>" + u.getNom().toHtmlEscaped() + "</td>";
        html += "<td>" + u.getPrenom().toHtmlEscaped() + "</td>";
        html += "<td>" + u.getTel() + "</td>";
        html += "<td>" + u.getRole() + "</td>";
        html += QString("<td>") + (aAcces(u.getRole()) ? "Oui" : "Non") + "</td>";
        html += "<td>" + u.getEmail().toHtmlEscaped() + "</td>";
        html += "</tr>";
    }

    html += "</table></body></html>";

    document.setHtml(html);
    document.print(&printer);

    QMessageBox::information(this, "Export PDF",
                             "Le fichier PDF a été créé dans :\n\n" + chemin);

    enregistrerAction("Export PDF des utilisateurs");
}
