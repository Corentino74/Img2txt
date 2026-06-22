//Traducteur.h

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QTranslator;

class Traducteur : public QObject
{
    Q_OBJECT

public:
    // Accès à l'instance unique (créée au premier appel).
    static Traducteur* instance();

    // Applique une langue ("fr", "en", "es") : (re)charge le .qm et l'installe,
    // ce qui déclenche la retraduction à chaud de toutes les fenêtres.
    void appliquerLangue(const QString& code);

    // Code de la langue actuellement active.
    QString langueActuelle() const { return code_; }

    // Langues proposées par l'application.
    static QStringList languesDisponibles();        // {"fr", "en", "es"}
    static QString nomLangue(const QString& code);   // "Français", "English", "Español"

signals:
    void langueChangee(const QString& code);

private:
    explicit Traducteur(QObject* parent = nullptr);

    QTranslator* traducteur_ = nullptr;  // traducteur installé pour la langue courante
    QString code_;                       // code de langue courant
};
