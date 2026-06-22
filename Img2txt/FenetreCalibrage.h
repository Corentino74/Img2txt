#pragma once
#include <QWidget>
#include <QString>
#include <QComboBox>
#include <QSpinBox>
#include <QPushButton>
#include <QTextEdit>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QScrollArea>
#include <QPropertyAnimation>
#include <QRadioButton>
#include <QButtonGroup>
#include <QStackedWidget>
#include <QLineEdit>
#include "fonctions.h"
#include "FenetreTraduisible.h"

// Modes de calibrage
enum class ModeCalibrage {
    SIMPLE,          // Mode monochrome classique
    COULEUR_1CARA,   // 1 caractère avec couleurs
    COULEUR_MULTI    // Palette ASCII + couleurs
};

// Données nécessaires à la génération de l'aperçu couleur (regroupées pour passer
// à la fonction de génération sans accéder aux widgets Qt).
struct ApercuJob {
    ModeCalibrage mode = ModeCalibrage::COULEUR_1CARA;
    Image imageCouleur;          // pixels RGB (déjà redimensionnés)
    ImagePGM imagePGM;           // niveaux de gris pour le choix du caractère (mode multi)
    PaletteCouleur palette;      // palette couleur (+ caractères pour le mode multi)
    std::string caractere;       // caractère unique (mode 1 cara)
    bool inverser = false;       // inversion des couleurs/niveaux
};

// Résultat de la génération d'aperçu couleur.
struct ApercuResultat {
    QString corps;               // corps HTML coloré (spans)
    int colonnes = 0;
    int lignes = 0;
};

class FenetreCalibrage : public FenetreTraduisible
{
    Q_OBJECT

public:
    explicit FenetreCalibrage(const ImagePGM& image, const QString& cheminPGM, const QString& cheminOriginal, QWidget* parent = nullptr);
    ~FenetreCalibrage();

signals:
    void retourChargement();

private slots:
    void onRecharger();
    void onEnregistrer();
    void onInverser();
    void onRedimensionner();
    void onRetour();
    void onCopier();                      // Copier le résultat dans le presse-papier
    void onChangerPalette(int index);
    void onLargeurChanged(int valeur);    // Maintien du ratio
    void onHauteurChanged(int valeur);    // Maintien du ratio
    void onModeChange();                  // Changement de mode (Simple/Couleur1/Multi)

protected:
    // Ctrl + molette = redimensionner l'image ; molette seule = défilement normal.
    bool eventFilter(QObject* obj, QEvent* event) override;
    // Réajuster la taille de la police pour garder l'art entier et aussi grand que possible.
    void resizeEvent(QResizeEvent* event) override;

private:
    void setupUI();
    void actualiserApercu();
    QString genererApercu();
    void animerPanneau(bool visible);     // Animation du panneau

    // --- Aperçu auto-ajusté (refonte v5.0) ---
    // Calcule la taille de police (en pixels) pour que l'art (colonnes x lignes)
    // tienne en entier dans la zone d'aperçu, aussi grand que possible.
    int calculerTaillePolice(int colonnes, int lignes) const;
    // Affiche le contenu d'aperçu déjà généré avec la police auto-ajustée.
    void appliquerApercu();

    // Statut coloré (centralise le style répété du label de statut).
    enum class Statut { Succes, EnCours, Erreur, Neutre };
    void setStatut(const QString& texte, Statut type);

    ImagePGM imageOriginale;
    ImagePGM imageActuelle;
    QString cheminPGM;
    std::vector<std::string> paletteActuelle;

    // État couleur (lazy loading)
    ModeCalibrage modeActuel;
    Image imageCouleur;                   // Chargée uniquement si mode couleur
    Image imageCouleurOriginale;          // Version originale pour redimensionnement
    bool imageCouleurChargee;
    QString cheminImageOriginale;
    PaletteCouleur paletteCouleurActuelle;

    // Maintien du ratio
    double ratioOriginal;                 // Ratio largeur/hauteur
    bool majRatioEnCours;                 // Éviter les boucles infinies

    // Sélection de mode
    QRadioButton* radioSimple;
    QRadioButton* radioCouleur1;
    QRadioButton* radioCouleurMulti;
    QButtonGroup* groupMode;

    // Panel dynamique (3 modes)
    QStackedWidget* stackedPanels;

    // Widgets communs
    QComboBox* comboPalette;
    QSpinBox* spinLargeur;
    QSpinBox* spinHauteur;
    QCheckBox* checkInverser;
    QPushButton* btnRecharger;
    QPushButton* btnEnregistrer;
    QPushButton* btnCopier;
    QPushButton* btnRetour;
    QTextEdit* textApercu;
    QLabel* lblInfo;
    QLabel* lblStatut;

    // Contenu d'aperçu généré (réutilisé pour le réajustement à la taille de la fenêtre)
    QString contenuSimple;        // Texte brut (mode Simple ou message d'attente)
    QString contenuHtmlCorps;     // Corps HTML coloré (spans) des modes couleur
    bool apercuEstHtml = false;   // true => afficher contenuHtmlCorps, false => contenuSimple
    int apercuColonnes = 0;       // Nombre de colonnes de l'art courant
    int apercuLignes = 0;         // Nombre de lignes de l'art courant

    // Widgets mode Couleur 1 cara
    QComboBox* comboCaractere;
    QLineEdit* lineCaractereCustom;
    QComboBox* comboPaletteCouleur1;
    QCheckBox* checkInverserCouleur1;
    QLabel* lblWarningCouleur1;

    // Widgets mode Couleur Multi
    QComboBox* comboPaletteAscii;
    QComboBox* comboPaletteCouleurMulti;
    QSpinBox* spinRed;
    QSpinBox* spinGreen;
    QSpinBox* spinBlue;
    QCheckBox* checkInverserCouleurMulti;
    QLabel* lblWarningCouleurMulti;
};
