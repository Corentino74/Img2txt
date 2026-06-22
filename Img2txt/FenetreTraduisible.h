/*
FenetreTraduisible.h
Classe de base pour les fenêtres dont les textes doivent pouvoir changer de langue

  1. À la création de chaque widget, on enregistre une petite fonction qui pose son texte traduit -> enregistrerTraduction([...]{ ... tr(...) });
  2. Quand l'utilisateur change de langue, Qt installe un nouveau QTranslator
     et envoie un évènement QEvent::LanguageChange à TOUS les widgets ;
  3. changeEvent() intercepte cet évènement et rejoue toutes les fonctions
     enregistrées -> les textes sont recalculés dans la nouvelle langue.

Pas de Q_OBJECT ici : la classe n'a ni signal ni slot propre, elle ne fait que
surcharger la méthode virtuelle changeEvent() héritée de QWidget.
*/

#pragma once

#include <QWidget>
#include <QEvent>
#include <vector>
#include <functional>
#include "Traducteur.h"

class FenetreTraduisible : public QWidget
{
public:
    explicit FenetreTraduisible(QWidget* parent = nullptr) : QWidget(parent)
    {
        // Ces fenêtres ne sont pas top-level (elles vivent dans un QStackedWidget),
        // donc Qt ne leur envoie PAS automatiquement QEvent::LanguageChange. On se
        // branche donc directement sur le signal du Traducteur pour retraduire de
        // façon déterministe. Le contexte 'this' assure la déconnexion à la destruction.
        connect(Traducteur::instance(), &Traducteur::langueChangee,
                this, [this]{ retranslerUI(); });
    }

protected:
    // Enregistre une action de (re)traduction ET l'exécute une première fois
    // (pour poser le texte initial au moment de la création du widget).
    void enregistrerTraduction(std::function<void()> action)
    {
        action();
        actionsTraduction_.push_back(std::move(action));
    }

    // Rejoue toutes les actions enregistrées dans la langue courante de l'app.
    void retranslerUI()
    {
        for (auto& action : actionsTraduction_) {
            action();
        }
    }

    // Qt envoie LanguageChange à tous les widgets quand un traducteur est
    // installé/retiré : c'est notre signal pour tout retraduire.
    void changeEvent(QEvent* event) override
    {
        if (event->type() == QEvent::LanguageChange) {
            retranslerUI();
        }
        QWidget::changeEvent(event);
    }

private:
    std::vector<std::function<void()>> actionsTraduction_;
};
