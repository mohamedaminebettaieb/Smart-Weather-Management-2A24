SMART WEATHER MANAGEMENT - Integration complete : Equipements + Techniciens + Bureaux (metiers avances)
=======================================================================================================

PROJET QMAKE : ouvrir SmartWeather.pro dans Qt Creator.
  Executer qmake > Nettoyer tout > Reconstruire tout > Executer.
  (ou en ligne de commande : qmake SmartWeather.pro && make / mingw32-make)

BASE : projet "Integration Equipements + Techniciens" (login, menu, equipements + QR code +
       prediction maintenance, techniciens + maintenance + recrutement par analyse de CV).

AJOUT DU MODULE BUREAUX (metiers avances) :
  bureau.h / bureau.cpp     -> tri et recherche faits par Oracle (trier(), rechercher())
  gbureaux.h / gbureaux.cpp -> interface bureaux avec metiers : tri, recherche,
                               recommandation de nouveaux bureaux (score, priorite, carte)

CORRECTION REPRISE DU MODULE BUREAUX DANS equipement.cpp :
  recherche d'equipements : model->setQuery(std::move(query)) (Qt 6, pas de copie de QSqlQuery).

Fichiers non modifies par rapport a l'integration Equipements/Techniciens : tous les autres.
AUCUN SCRIPT SQL : tables BUREAUX, EQUIPEMENTS, TECHNICIENS, MAINTENIR, STATIONS, UTILISATEURS existantes.

IDENTIFIANTS ORACLE : connection.cpp (source ODBC Source_Projet2A) - utilisateur / mot de passe a adapter.

INTEGRATION DU MODULE UTILISATEURS (Donia)
  Remplace utilisateur.h/.cpp et gutilisateur.h/.cpp par la version Donia :
  roles (ROLE_UTILISATEUR), question secrete (QUESTION_SECRETE / REPONSE_SECRETE hachee SHA-256),
  recuperation du mot de passe par question secrete, validations nom/prenom.
  Signaux loginSucceeded() / loggedOut() conserves (utilises par SmartWeatherWindow).
  Compte demo "ahmed@gmail.com" retire : on se connecte avec un vrai utilisateur de la base.
  connection.cpp : DSN Source_projet2A, utilisateur donia (a adapter sur chaque PC).
  BASE : executer utilisateurs_migration.sql (colonnes ROLE_UTILISATEUR, QUESTION_SECRETE,
  REPONSE_SECRETE sur UTILISATEURS) une seule fois, sinon la table ne correspond pas au code.
