#include "Traducteur.h"

#include <QTranslator>
#include <QCoreApplication>
#include <QApplication>

// L'app démarre toujours en français (langue source) : code initial = "fr",
// aucun traducteur chargé tant que l'utilisateur ne change pas de langue.
Traducteur::Traducteur(QObject* parent) : QObject(parent), code_("fr") {}

Traducteur* Traducteur::instance()
{
    // Instance unique, rattachée à l'application (détruite avec elle).
    static Traducteur* inst = new Traducteur(qApp);
    return inst;
}

QStringList Traducteur::languesDisponibles()
{
    return { "fr", "en", "es" };
}

QString Traducteur::nomLangue(const QString& code)
{
    if (code == "en") return QStringLiteral("English");
    if (code == "es") return QStringLiteral("Español");   // Español
    return QStringLiteral("Français");                    // Français (défaut)
}

void Traducteur::appliquerLangue(const QString& code)
{
    // Retirer et détruire l'éventuel traducteur précédent.
    if (traducteur_) {
        qApp->removeTranslator(traducteur_);
        delete traducteur_;
        traducteur_ = nullptr;
    }

    //Pour les autres langues, on charge le .qm depuis les ressources embarquées (:/i18n/img2txt_<code>.qm).
    if (code != "fr") {
        traducteur_ = new QTranslator(this);
        const QString chemin = QStringLiteral(":/i18n/img2txt_%1.qm").arg(code);
        if (traducteur_->load(chemin)) {
            qApp->installTranslator(traducteur_);  // déclenche QEvent::LanguageChange
        } else {
            // Échec de chargement : on revient proprement au français source.
            delete traducteur_;
            traducteur_ = nullptr;
        }
    }

    code_ = code;
    emit langueChangee(code);
}
