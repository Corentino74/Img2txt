#include "FenetreCalibrage.h"
#include <QSplitter>
#include <QDir>
#include <QApplication>
#include <QTextDocument>
#include <QClipboard>
#include <QMimeData>
#include <QWheelEvent>
#include <QFontMetrics>
#include <QResizeEvent>
#include <algorithm>
#include <sstream>

// Génère le corps HTML coloré de l'aperçu (synchrone : appelé sur le thread UI).
static ApercuResultat genererCorpsCouleur(const ApercuJob& job)
{
    ApercuResultat res;
    std::stringstream html;

    // Recherche de couleur construite UNE fois pour tout l'aperçu (k-d tree + cache).
    RechercheCouleur recherche(job.palette);

    if (job.mode == ModeCalibrage::COULEUR_1CARA) {
        // Un seul caractère, seule la couleur varie
        for (int y = 0; y < job.imageCouleur.hauteur; y += 2) {
            for (int x = 0; x < job.imageCouleur.largeur; ++x) {
                auto [r, g, b] = job.imageCouleur.pixelsRGB[y * job.imageCouleur.largeur + x];
                if (job.inverser) { r = 255 - r; g = 255 - g; b = 255 - b; }

                int couleurIndex = recherche.trouver(r, g, b);
                const CouleurRGB& couleur = job.palette.couleurs[couleurIndex];

                html << "<span style=\"color:rgb(" << (int)couleur.r << "," << (int)couleur.g << "," << (int)couleur.b << ");\">"
                     << job.caractere << "</span>";
            }
            html << "\n";
        }
    } else {
        // Mode multi : caractère selon le niveau de gris, couleur selon le RGB
        ImagePGM img = job.imagePGM;
        if (job.inverser) img = inverserCouleurs(img);

        const int nbCar = static_cast<int>(job.palette.caracteres.size());
        for (int y = 0; y < img.hauteur; y += 2) {
            for (int x = 0; x < img.largeur; ++x) {
                unsigned char gris = img.pixels[y * img.largeur + x];
                int charIndex = static_cast<int>((gris / 255.0) * (nbCar - 1));
                charIndex = std::max(0, std::min(charIndex, nbCar - 1));

                auto [r, g, b] = job.imageCouleur.pixelsRGB[y * job.imageCouleur.largeur + x];
                int couleurIndex = recherche.trouver(r, g, b);
                const CouleurRGB& couleur = job.palette.couleurs[couleurIndex];

                html << "<span style=\"color:rgb(" << (int)couleur.r << "," << (int)couleur.g << "," << (int)couleur.b << ");\">"
                     << job.palette.caracteres[charIndex] << "</span>";
            }
            html << "\n";
        }
    }

    res.corps = QString::fromStdString(html.str());
    res.colonnes = job.imageCouleur.largeur;
    res.lignes = (job.imageCouleur.hauteur + 1) / 2;
    return res;
}

// Correspondance index de combo → palette (source unique de vérité)
static std::vector<std::string> paletteAsciiParIndex(int index)
{
    switch (index) {
        case 0:  return getPaletteNormale();
        case 1:  return getPaletteParDefaut();
        case 2:  return getPaletteClassiqueEtendue();
        case 3:  return getPaletteBlocs();
        case 4:  return getPaletteOmbreLumiere();
        case 5:  return getPaletteNatureLumiere();
        case 6:  return getPaletteMedieval();
        case 7:  return getPaletteDetailsFins();
        case 8:  return getPaletteAquarelle();
        case 9:  return getPaletteGradients();
        case 10: return getPaletteCyberpunk();
        case 11: return getPalette2Bit();
        case 12: return getPaletteSaturation();
        case 13: return getPaletteLettresSeules();
        case 14: return getPaletteDetourage();
        case 15: return getPaletteReflet();
        case 16: return getPalettePoints();
        case 17: return getPaletteLignes();
        case 18: return getPaletteStippling();
        case 19: return getPaletteDithering();
        case 20: return getPaletteMinimaliste();
        case 21: return getPaletteMonospace();
        default: return getPaletteNormale();
    }
}

// Palette couleur du mode « Couleur 1 cara » (combo SANS option RGB : 0 = 8 couleurs).
static PaletteCouleur paletteCouleur1ParIndex(int index)
{
    switch (index) {
        case 0:  return getPaletteCouleur8();
        case 1:  return getPaletteCouleur16();
        case 2:  return getPaletteCouleur32();
        case 3:  return getPaletteCouleur64();
        case 4:  return getPaletteCouleur128();
        case 5:  return getPaletteCouleur256();
        case 6:  return getPaletteCouleur512();
        case 7:  return getPaletteCouleur1024();
        default: return getPaletteCouleur16();
    }
}

// Palette couleur du mode « Couleur multi » (combo AVEC « 1 couleur RGB » en index 0).
static PaletteCouleur paletteCouleurMultiParIndex(int index, int r, int g, int b)
{
    switch (index) {
        case 0:  return getPaletteCouleur1(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
        case 1:  return getPaletteCouleur8();
        case 2:  return getPaletteCouleur16();
        case 3:  return getPaletteCouleur32();
        case 4:  return getPaletteCouleur64();
        case 5:  return getPaletteCouleur128();
        case 6:  return getPaletteCouleur256();
        case 7:  return getPaletteCouleur512();
        case 8:  return getPaletteCouleur1024();
        default: return getPaletteCouleur16();
    }
}

FenetreCalibrage::FenetreCalibrage(const ImagePGM& image, const QString& cheminPGM, const QString& cheminOriginal, QWidget* parent)
    : FenetreTraduisible(parent)
    , imageOriginale(image)
    , imageActuelle(image)
    , cheminPGM(cheminPGM)
    , modeActuel(ModeCalibrage::SIMPLE)
    , imageCouleurChargee(false)
    , majRatioEnCours(false)
    , textApercu(nullptr)
{
    paletteActuelle = getPaletteParDefaut();

    // Stocker le chemin ORIGINAL pour lazy loading couleur
    cheminImageOriginale = cheminOriginal;

    // Calculer le ratio original
    ratioOriginal = static_cast<double>(image.largeur) / static_cast<double>(image.hauteur);

    setupUI();
    actualiserApercu();
}

FenetreCalibrage::~FenetreCalibrage()
{
}

void FenetreCalibrage::setupUI()
{
    enregistrerTraduction([this]{
        setWindowTitle(tr("Img2txt v5.0 - Convertisseur d'images en ASCII Art"));
    });
    resize(1200, 700);

    QVBoxLayout* layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setSpacing(0);
    layoutPrincipal->setContentsMargins(0, 0, 0, 0);

    // === TITRE ===
    QLabel* titre = new QLabel();
    titre->setAlignment(Qt::AlignCenter);
    titre->setStyleSheet("font-size: 18px; font-weight: bold; padding: 15px; background-color: #2B2B2B; color: white;");
    enregistrerTraduction([titre]{ titre->setText(tr("Aperçu de l'ASCII Art")); });
    layoutPrincipal->addWidget(titre);

    // === ZONE CENTRALE: Layout horizontal avec splitter ===
    QHBoxLayout* layoutCentral = new QHBoxLayout();
    layoutCentral->setSpacing(0);
    layoutCentral->setContentsMargins(0, 0, 0, 0);

    // --- PANNEAU GAUCHE ---
    QWidget* panneauGauche = new QWidget();
    panneauGauche->setMinimumWidth(350);
    panneauGauche->setMaximumWidth(400);
    panneauGauche->setStyleSheet("background-color: #3C3F41;");
    QVBoxLayout* layoutPanneau = new QVBoxLayout(panneauGauche);

    // Header du panneau
    QLabel* titrePanneau = new QLabel();
    titrePanneau->setStyleSheet("font-weight: bold; font-size: 16px; color: white; padding: 10px;");
    titrePanneau->setAlignment(Qt::AlignCenter);
    enregistrerTraduction([titrePanneau]{ titrePanneau->setText(tr("Calibrage de l'image")); });
    layoutPanneau->addWidget(titrePanneau);

    // Info image
    lblInfo = new QLabel();
    lblInfo->setStyleSheet("padding: 10px; background-color: #2B2B2B; color: white; border-radius: 5px; margin: 5px;");
    lblInfo->setWordWrap(true);
    enregistrerTraduction([this]{
        lblInfo->setText(tr("<b>Image chargée :</b><br>"
            "Dimensions originales : %1 x %2<br>"
            "Fichier : %3")
            .arg(imageOriginale.largeur)
            .arg(imageOriginale.hauteur)
            .arg(QFileInfo(cheminPGM).fileName()));
    });
    layoutPanneau->addWidget(lblInfo);

    // === SÉLECTION DU MODE ===
    QLabel* lblMode = new QLabel();
    lblMode->setStyleSheet("font-weight: bold; color: white; padding: 10px 10px 5px 10px;");
    enregistrerTraduction([lblMode]{ lblMode->setText(tr("Mode de conversion")); });
    layoutPanneau->addWidget(lblMode);

    QWidget* widgetModes = new QWidget();
    widgetModes->setStyleSheet("background-color: #2B2B2B; border-radius: 5px; margin: 5px;");
    QVBoxLayout* layoutModes = new QVBoxLayout(widgetModes);
    layoutModes->setSpacing(5);

    groupMode = new QButtonGroup(this);

    radioSimple = new QRadioButton();
    radioSimple->setStyleSheet("color: white; padding: 5px;");
    radioSimple->setChecked(true);
    enregistrerTraduction([this]{ radioSimple->setText(tr("Simple (monochrome)")); });
    groupMode->addButton(radioSimple, static_cast<int>(ModeCalibrage::SIMPLE));
    layoutModes->addWidget(radioSimple);

    radioCouleur1 = new QRadioButton();
    radioCouleur1->setStyleSheet("color: white; padding: 5px;");
    enregistrerTraduction([this]{ radioCouleur1->setText(tr("Couleur 1 cara")); });
    groupMode->addButton(radioCouleur1, static_cast<int>(ModeCalibrage::COULEUR_1CARA));
    layoutModes->addWidget(radioCouleur1);

    radioCouleurMulti = new QRadioButton();
    radioCouleurMulti->setStyleSheet("color: white; padding: 5px;");
    enregistrerTraduction([this]{ radioCouleurMulti->setText(tr("Couleur multi")); });
    groupMode->addButton(radioCouleurMulti, static_cast<int>(ModeCalibrage::COULEUR_MULTI));
    layoutModes->addWidget(radioCouleurMulti);

    connect(groupMode, &QButtonGroup::buttonClicked,
            this, &FenetreCalibrage::onModeChange);

    layoutPanneau->addWidget(widgetModes);

    // === PANELS DYNAMIQUES PAR MODE ===
    stackedPanels = new QStackedWidget();
    stackedPanels->setStyleSheet("background-color: transparent;");

    // --- PANEL 1: MODE SIMPLE ---
    QWidget* panelSimple = new QWidget();
    QVBoxLayout* layoutSimple = new QVBoxLayout(panelSimple);
    layoutSimple->setContentsMargins(0, 0, 0, 0);
    layoutSimple->setSpacing(5);

    // Groupe Palette
    QLabel* lblPalette = new QLabel();
    lblPalette->setStyleSheet("font-weight: bold; color: white; padding: 2px 10px 0px 10px;");
    enregistrerTraduction([lblPalette]{ lblPalette->setText(tr("Palettes")); });
    layoutSimple->addWidget(lblPalette);

    comboPalette = new QComboBox();
    comboPalette->setStyleSheet("QComboBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; } QComboBox:hover { border: 1px solid #357ABD; }");
    comboPalette->addItem("Normale");
    comboPalette->addItem("Classique");
    comboPalette->addItem(QString::fromUtf8("Classique Étendue"));
    comboPalette->addItem("Blocs");
    comboPalette->addItem("Clair Obscur");
    comboPalette->addItem(QString::fromUtf8("Nature/Lumière"));
    comboPalette->addItem(QString::fromUtf8("Médiéval"));
    comboPalette->addItem(QString::fromUtf8("Détails fins"));
    comboPalette->addItem("Aquarelle");
    comboPalette->addItem("Gradients");
    comboPalette->addItem("Cyberpunk");
    comboPalette->addItem("2-Bit (Noir & Blanc)");
    comboPalette->addItem(QString::fromUtf8("Haute Définition"));
    comboPalette->addItem("Lettres Seules");
    comboPalette->addItem(QString::fromUtf8("Détourage"));
    comboPalette->addItem("Reflet");
    comboPalette->addItem("Points (Dithering)");
    comboPalette->addItem(QString::fromUtf8("Lignes (Rétro)"));
    comboPalette->addItem("Stippling");
    comboPalette->addItem("Tramage");
    comboPalette->addItem("Minimaliste");
    comboPalette->addItem("Monospace");
    connect(comboPalette, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreCalibrage::onChangerPalette);
    connect(comboPalette, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutSimple->addWidget(comboPalette);

    // Checkbox Inverser
    checkInverser = new QCheckBox();
    checkInverser->setStyleSheet("QCheckBox { color: white; padding: 5px; }");
    checkInverser->setChecked(true);
    enregistrerTraduction([this]{ checkInverser->setText(tr("Inverser les couleurs")); });
    connect(checkInverser, &QCheckBox::stateChanged,
        this, &FenetreCalibrage::actualiserApercu);
    layoutSimple->addWidget(checkInverser);

    stackedPanels->addWidget(panelSimple);

    // --- PANEL 2: MODE COULEUR 1 CARA ---
    QWidget* panelCouleur1 = new QWidget();
    QVBoxLayout* layoutCouleur1 = new QVBoxLayout(panelCouleur1);
    layoutCouleur1->setContentsMargins(0, 0, 0, 0);
    layoutCouleur1->setSpacing(5);

    QLabel* lblCaractere = new QLabel();
    lblCaractere->setStyleSheet("font-weight: bold; color: white; padding: 10px 10px 5px 10px;");
    enregistrerTraduction([lblCaractere]{ lblCaractere->setText(tr("Caractère à utiliser")); });
    layoutCouleur1->addWidget(lblCaractere);

    comboCaractere = new QComboBox();
    comboCaractere->setStyleSheet("QComboBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    comboCaractere->addItem(QString::fromUtf8("█ - Bloc plein"));
    comboCaractere->addItem(QString::fromUtf8("▓ - Bloc moyen"));
    comboCaractere->addItem(QString::fromUtf8("▒ - Bloc léger"));
    comboCaractere->addItem(QString::fromUtf8("░ - Bloc très léger"));
    comboCaractere->addItem(QString::fromUtf8("@ - Arobase"));
    comboCaractere->addItem(QString::fromUtf8("# - Dièse"));
    comboCaractere->addItem(QString::fromUtf8("* - Étoile"));
    comboCaractere->addItem(QString::fromUtf8("+ - Plus"));
    connect(comboCaractere, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleur1->addWidget(comboCaractere);

    QLabel* lblCustom = new QLabel();
    lblCustom->setStyleSheet("color: white; padding: 10px 10px 5px 10px;");
    enregistrerTraduction([lblCustom]{ lblCustom->setText(tr("ou Caractère personnalisé :")); });
    layoutCouleur1->addWidget(lblCustom);

    lineCaractereCustom = new QLineEdit();
    lineCaractereCustom->setStyleSheet("QLineEdit { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    enregistrerTraduction([this]{ lineCaractereCustom->setPlaceholderText(tr("Tapez un caractère ou mot...")); });
    connect(lineCaractereCustom, &QLineEdit::textChanged,
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleur1->addWidget(lineCaractereCustom);

    comboPaletteCouleur1 = new QComboBox();
    comboPaletteCouleur1->setStyleSheet("QComboBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    comboPaletteCouleur1->addItem("8 couleurs ANSI");
    comboPaletteCouleur1->addItem("16 couleurs ANSI");
    comboPaletteCouleur1->addItem("32 couleurs");
    comboPaletteCouleur1->addItem("64 couleurs");
    comboPaletteCouleur1->addItem("128 couleurs");
    comboPaletteCouleur1->addItem("256 couleurs xterm");
    comboPaletteCouleur1->addItem("512 couleurs");
    comboPaletteCouleur1->addItem("1024 couleurs");
    comboPaletteCouleur1->setCurrentIndex(1); // 16 couleurs par défaut
    connect(comboPaletteCouleur1, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleur1->addWidget(comboPaletteCouleur1);

    // Checkbox Inverser couleurs pour mode couleur 1 cara
    checkInverserCouleur1 = new QCheckBox();
    checkInverserCouleur1->setStyleSheet("QCheckBox { color: white; padding: 10px; background-color: #3B3B3B; }");
    checkInverserCouleur1->setChecked(false);
    enregistrerTraduction([this]{ checkInverserCouleur1->setText(tr("Inverser les couleurs")); });
    connect(checkInverserCouleur1, &QCheckBox::stateChanged,
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleur1->addWidget(checkInverserCouleur1);

    lblWarningCouleur1 = new QLabel("");
    lblWarningCouleur1->setStyleSheet("color: #FFA500; padding: 5px; font-style: italic;");
    lblWarningCouleur1->setWordWrap(true);
    layoutCouleur1->addWidget(lblWarningCouleur1);

    stackedPanels->addWidget(panelCouleur1);

    // --- PANEL 3: MODE COULEUR MULTI ---
    QWidget* panelCouleurMulti = new QWidget();
    QVBoxLayout* layoutCouleurMulti = new QVBoxLayout(panelCouleurMulti);
    layoutCouleurMulti->setContentsMargins(0, 0, 0, 0);
    layoutCouleurMulti->setSpacing(5);

    QLabel* lblPaletteAscii = new QLabel();
    lblPaletteAscii->setStyleSheet("font-weight: bold; color: white; padding: 10px 10px 5px 10px;");
    enregistrerTraduction([lblPaletteAscii]{ lblPaletteAscii->setText(tr("Palette ASCII")); });
    layoutCouleurMulti->addWidget(lblPaletteAscii);

    comboPaletteAscii = new QComboBox();
    comboPaletteAscii->setStyleSheet("QComboBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    // Réutiliser TOUTES les palettes du mode simple
    comboPaletteAscii->addItem("Normale");
    comboPaletteAscii->addItem("Classique");
    comboPaletteAscii->addItem(QString::fromUtf8("Classique Étendue"));
    comboPaletteAscii->addItem("Blocs");
    comboPaletteAscii->addItem("Clair Obscur");
    comboPaletteAscii->addItem(QString::fromUtf8("Nature/Lumière"));
    comboPaletteAscii->addItem(QString::fromUtf8("Médiéval"));
    comboPaletteAscii->addItem(QString::fromUtf8("Détails fins"));
    comboPaletteAscii->addItem("Aquarelle");
    comboPaletteAscii->addItem("Gradients");
    comboPaletteAscii->addItem("Cyberpunk");
    comboPaletteAscii->addItem("2-Bit (Noir & Blanc)");
    comboPaletteAscii->addItem(QString::fromUtf8("Haute Définition"));
    comboPaletteAscii->addItem("Lettres Seules");
    comboPaletteAscii->addItem(QString::fromUtf8("Détourage"));
    comboPaletteAscii->addItem("Reflet");
    comboPaletteAscii->addItem("Points (Dithering)");
    comboPaletteAscii->addItem(QString::fromUtf8("Lignes (Rétro)"));
    comboPaletteAscii->addItem("Stippling");
    comboPaletteAscii->addItem("Tramage");
    comboPaletteAscii->addItem("Minimaliste");
    comboPaletteAscii->addItem("Monospace");
    connect(comboPaletteAscii, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleurMulti->addWidget(comboPaletteAscii);

    comboPaletteCouleurMulti = new QComboBox();
    comboPaletteCouleurMulti->setStyleSheet("QComboBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    comboPaletteCouleurMulti->addItem("1 couleur (RGB personnalisé)");
    comboPaletteCouleurMulti->addItem("8 couleurs ANSI");
    comboPaletteCouleurMulti->addItem("16 couleurs ANSI");
    comboPaletteCouleurMulti->addItem("32 couleurs");
    comboPaletteCouleurMulti->addItem("64 couleurs");
    comboPaletteCouleurMulti->addItem("128 couleurs");
    comboPaletteCouleurMulti->addItem("256 couleurs xterm");
    comboPaletteCouleurMulti->addItem("512 couleurs");
    comboPaletteCouleurMulti->addItem("1024 couleurs");
    comboPaletteCouleurMulti->setCurrentIndex(2); // 16 couleurs par défaut
    connect(comboPaletteCouleurMulti, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleurMulti->addWidget(comboPaletteCouleurMulti);

    // SpinBox RGB (visible si palette 1 couleur)
    QLabel* lblRGB = new QLabel();
    lblRGB->setStyleSheet("color: white; padding: 10px 10px 5px 10px;");
    enregistrerTraduction([lblRGB]{ lblRGB->setText(tr("Couleur personnalisée (RGB) :")); });
    layoutCouleurMulti->addWidget(lblRGB);

    QHBoxLayout* layoutRGB = new QHBoxLayout();
    QLabel* lblR = new QLabel("R:");
    lblR->setStyleSheet("color: white;");
    layoutRGB->addWidget(lblR);
    spinRed = new QSpinBox();
    spinRed->setStyleSheet("QSpinBox { background-color: #2B2B2B; color: white; padding: 3px; }");
    spinRed->setRange(0, 255);
    spinRed->setValue(255);
    connect(spinRed, QOverload<int>::of(&QSpinBox::valueChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutRGB->addWidget(spinRed);

    QLabel* lblG = new QLabel("G:");
    lblG->setStyleSheet("color: white;");
    layoutRGB->addWidget(lblG);
    spinGreen = new QSpinBox();
    spinGreen->setStyleSheet("QSpinBox { background-color: #2B2B2B; color: white; padding: 3px; }");
    spinGreen->setRange(0, 255);
    spinGreen->setValue(255);
    connect(spinGreen, QOverload<int>::of(&QSpinBox::valueChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutRGB->addWidget(spinGreen);

    QLabel* lblB = new QLabel("B:");
    lblB->setStyleSheet("color: white;");
    layoutRGB->addWidget(lblB);
    spinBlue = new QSpinBox();
    spinBlue->setStyleSheet("QSpinBox { background-color: #2B2B2B; color: white; padding: 3px; }");
    spinBlue->setRange(0, 255);
    spinBlue->setValue(255);
    connect(spinBlue, QOverload<int>::of(&QSpinBox::valueChanged),
        this, &FenetreCalibrage::actualiserApercu);
    layoutRGB->addWidget(spinBlue);

    layoutCouleurMulti->addLayout(layoutRGB);

    // Checkbox Inverser couleurs pour mode couleur multi
    checkInverserCouleurMulti = new QCheckBox();
    checkInverserCouleurMulti->setStyleSheet("QCheckBox { color: white; padding: 10px; background-color: #3B3B3B; }");
    checkInverserCouleurMulti->setChecked(false);
    enregistrerTraduction([this]{ checkInverserCouleurMulti->setText(tr("Inverser les couleurs")); });
    connect(checkInverserCouleurMulti, &QCheckBox::stateChanged,
        this, &FenetreCalibrage::actualiserApercu);
    layoutCouleurMulti->addWidget(checkInverserCouleurMulti);

    lblWarningCouleurMulti = new QLabel("");
    lblWarningCouleurMulti->setStyleSheet("color: #FFA500; padding: 5px; font-style: italic;");
    lblWarningCouleurMulti->setWordWrap(true);
    layoutCouleurMulti->addWidget(lblWarningCouleurMulti);

    stackedPanels->addWidget(panelCouleurMulti);

    // Ajouter le stacked widget au panneau
    layoutPanneau->addWidget(stackedPanels);

    // === CONTRÔLES COMMUNS (redimensionnement) ===
    QLabel* lblRedim = new QLabel();
    lblRedim->setStyleSheet("font-weight: bold; color: white; padding: 10px 10px 5px 10px;");
    enregistrerTraduction([lblRedim]{ lblRedim->setText(tr("Redimensionnement")); });
    layoutPanneau->addWidget(lblRedim);

    QHBoxLayout* layoutLargeur = new QHBoxLayout();
    QLabel* lblLarg = new QLabel();
    lblLarg->setStyleSheet("color: white; padding-left: 10px;");
    enregistrerTraduction([lblLarg]{ lblLarg->setText(tr("Largeur :")); });
    layoutLargeur->addWidget(lblLarg);
    spinLargeur = new QSpinBox();
    spinLargeur->setStyleSheet("QSpinBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    spinLargeur->setMinimum(10);
    spinLargeur->setMaximum(5000);
    spinLargeur->setValue(imageOriginale.largeur);
    connect(spinLargeur, QOverload<int>::of(&QSpinBox::valueChanged),
        this, &FenetreCalibrage::onLargeurChanged);
    layoutLargeur->addWidget(spinLargeur);
    layoutPanneau->addLayout(layoutLargeur);

    QHBoxLayout* layoutHauteur = new QHBoxLayout();
    QLabel* lblHaut = new QLabel();
    lblHaut->setStyleSheet("color: white; padding-left: 10px;");
    enregistrerTraduction([lblHaut]{ lblHaut->setText(tr("Hauteur :")); });
    layoutHauteur->addWidget(lblHaut);
    spinHauteur = new QSpinBox();
    spinHauteur->setStyleSheet("QSpinBox { background-color: #2B2B2B; color: white; padding: 5px; border: 1px solid #4A90E2; }");
    spinHauteur->setMinimum(10);
    spinHauteur->setMaximum(5000);
    spinHauteur->setValue(imageOriginale.hauteur);
    connect(spinHauteur, QOverload<int>::of(&QSpinBox::valueChanged),
        this, &FenetreCalibrage::onHauteurChanged);
    layoutHauteur->addWidget(spinHauteur);
    layoutPanneau->addLayout(layoutHauteur);

    layoutPanneau->addStretch();

    // Statut
    lblStatut = new QLabel("");
    lblStatut->setStyleSheet("color: #27AE60; font-weight: bold; padding: 10px; background-color: #2B2B2B;");
    lblStatut->setAlignment(Qt::AlignCenter);
    lblStatut->setWordWrap(true);
    layoutPanneau->addWidget(lblStatut);

    // Boutons en bas
    btnEnregistrer = new QPushButton();
    btnEnregistrer->setIcon(QIcon(":/illustrations/download.png"));
    btnEnregistrer->setIconSize(QSize(32, 32));
    btnEnregistrer->setMinimumHeight(50);
    btnEnregistrer->setStyleSheet("QPushButton { background-color: #27AE60; color: white; font-weight: bold; border-radius: 5px; text-align: left; padding-left: 10px; } QPushButton:hover { background-color: #229954; }");
    enregistrerTraduction([this]{ btnEnregistrer->setText(tr("  Enregistrer")); });
    connect(btnEnregistrer, &QPushButton::clicked, this, &FenetreCalibrage::onEnregistrer);
    layoutPanneau->addWidget(btnEnregistrer);

    // Bouton "Copier dans le presse-papier"
    btnCopier = new QPushButton();
    btnCopier->setIcon(QIcon(":/illustrations/box.png"));
    btnCopier->setIconSize(QSize(28, 28));
    btnCopier->setMinimumHeight(45);
    btnCopier->setStyleSheet("QPushButton { background-color: #4A90E2; color: white; font-weight: bold; border-radius: 5px; text-align: left; padding-left: 10px; } QPushButton:hover { background-color: #357ABD; }");
    enregistrerTraduction([this]{ btnCopier->setText(tr("  Copier dans le presse-papier")); });
    connect(btnCopier, &QPushButton::clicked, this, &FenetreCalibrage::onCopier);
    layoutPanneau->addWidget(btnCopier);

    btnRetour = new QPushButton();
    btnRetour->setMinimumHeight(45);
    btnRetour->setStyleSheet("QPushButton { background-color: #7F8C8D; color: white; font-weight: bold; border-radius: 5px; } QPushButton:hover { background-color: #95A5A6; }");
    enregistrerTraduction([this]{ btnRetour->setText(tr("< Retour")); });
    connect(btnRetour, &QPushButton::clicked, this, &FenetreCalibrage::onRetour);
    layoutPanneau->addWidget(btnRetour);

    layoutCentral->addWidget(panneauGauche);

    // --- PANNEAU DROIT: Aperçu ---
    QWidget* panneauApercu = new QWidget();
    panneauApercu->setStyleSheet("background-color: #2B2B2B;");
    QVBoxLayout* layoutApercu = new QVBoxLayout(panneauApercu);
    layoutApercu->setSpacing(5);
    layoutApercu->setContentsMargins(5, 5, 5, 5);

    QScrollArea* scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);
    scrollArea->setStyleSheet("QScrollArea { background-color: #2B2B2B; border: none; }");

    textApercu = new QTextEdit();
    textApercu->setReadOnly(true);
    textApercu->setFont(QFont("Courier New", 8));
    // Désactiver le retour à la ligne automatique : sinon les lignes d'ASCII plus
    // larges que la zone d'aperçu sont coupées et repliées, ce qui décale les
    // caractères et casse la grille (effet "bouille"). Avec l'auto-ajustement de
    // la police (refonte v5.0), l'art tient de toute façon entièrement dans la zone.
    textApercu->setLineWrapMode(QTextEdit::NoWrap);
    textApercu->setStyleSheet("background-color: black; color: white; border: 1px solid #4A90E2;");
    // Capturer Ctrl + molette sur la zone d'aperçu pour redimensionner l'image
    // (et neutraliser le zoom de texte intégré de QTextEdit).
    textApercu->viewport()->installEventFilter(this);
    textApercu->installEventFilter(this);

    scrollArea->setWidget(textApercu);
    layoutApercu->addWidget(scrollArea);

    // Indice d'utilisation pour le redimensionnement à la molette
    QLabel* lblAstuce = new QLabel();
    lblAstuce->setStyleSheet("color: #9E9E9E; font-style: italic; padding: 2px 5px;");
    lblAstuce->setAlignment(Qt::AlignCenter);
    enregistrerTraduction([lblAstuce]{ lblAstuce->setText(tr("Astuce : Ctrl + molette sur l'aperçu pour redimensionner l'image")); });
    layoutApercu->addWidget(lblAstuce);

    layoutCentral->addWidget(panneauApercu, 1);

    layoutPrincipal->addLayout(layoutCentral, 1);
}

// Changement de palette (mode Simple) : délègue à la correspondance centralisée.
void FenetreCalibrage::onChangerPalette(int index)
{
    paletteActuelle = paletteAsciiParIndex(index);
}

void FenetreCalibrage::onRedimensionner()
{
    int nouvelleLargeur = spinLargeur->value();
    int nouvelleHauteur = spinHauteur->value();

    qDebug() << "[onRedimensionner] DEBUT - Demande:" << nouvelleLargeur << "x" << nouvelleHauteur;
    
    // Toujours redimensionner depuis l'originale
    imageActuelle = redimensionnerImage(imageOriginale, nouvelleLargeur, nouvelleHauteur);
    qDebug() << "  imageActuelle après redim:" << imageActuelle.largeur << "x" << imageActuelle.hauteur;
    
    // Redimensionner l'image couleur DEPUIS l'originale stockée
    if (imageCouleurChargee) {
        qDebug() << "  imageCouleurOriginale:" << imageCouleurOriginale.largeur << "x" << imageCouleurOriginale.hauteur;
        qDebug() << "  imageCouleur AVANT redim:" << imageCouleur.largeur << "x" << imageCouleur.hauteur;
        
        imageCouleur = redimensionnerImageCouleur(imageCouleurOriginale, nouvelleLargeur, nouvelleHauteur);
        
        qDebug() << "  imageCouleur APRES redim:" << imageCouleur.largeur << "x" << imageCouleur.hauteur;
        qDebug() << "  pixelsRGB.size():" << imageCouleur.pixelsRGB.size() << "(attendu:" << (nouvelleLargeur*nouvelleHauteur) << ")";
    }
    
    qDebug() << "[onRedimensionner] FIN";
    actualiserApercu();
}

// ✨ Maintien du ratio lors du changement de largeur
void FenetreCalibrage::onLargeurChanged(int valeur)
{
    if (majRatioEnCours) return;  // Éviter les boucles infinies

    majRatioEnCours = true;

    // Calculer la nouvelle hauteur en maintenant le ratio
    int nouvelleHauteur = static_cast<int>(valeur / ratioOriginal);
    if (nouvelleHauteur < spinHauteur->minimum()) nouvelleHauteur = spinHauteur->minimum();
    if (nouvelleHauteur > spinHauteur->maximum()) nouvelleHauteur = spinHauteur->maximum();

    spinHauteur->setValue(nouvelleHauteur);

    majRatioEnCours = false;

    onRedimensionner();
}

// Maintien du ratio lors du changement de hauteur
void FenetreCalibrage::onHauteurChanged(int valeur)
{
    if (majRatioEnCours) return;  // Éviter les boucles infinies

    majRatioEnCours = true;

    // Calculer la nouvelle largeur en maintenant le ratio
    int nouvelleLargeur = static_cast<int>(valeur * ratioOriginal);
    if (nouvelleLargeur < spinLargeur->minimum()) nouvelleLargeur = spinLargeur->minimum();
    if (nouvelleLargeur > spinLargeur->maximum()) nouvelleLargeur = spinLargeur->maximum();

    spinLargeur->setValue(nouvelleLargeur);

    majRatioEnCours = false;

    onRedimensionner();
}

// Applique le texte et le style (couleur sémantique) au label de statut.
void FenetreCalibrage::setStatut(const QString& texte, Statut type)
{
    QString couleur;
    switch (type) {
        case Statut::Succes:  couleur = "#27AE60"; break;  // vert
        case Statut::EnCours: couleur = "#FFA500"; break;  // orange
        case Statut::Erreur:  couleur = "#E74C3C"; break;  // rouge
        case Statut::Neutre:  couleur = "#9E9E9E"; break;  // gris
    }
    lblStatut->setText(texte);
    lblStatut->setStyleSheet(QString("color: %1; font-weight: bold; padding: 10px; background-color: #2B2B2B;").arg(couleur));
}

void FenetreCalibrage::onRecharger()
{
    setStatut(tr("⏳ Génération en cours..."), Statut::EnCours);
    QApplication::processEvents();

    actualiserApercu();

    setStatut(tr("✓ Aperçu rechargé"), Statut::Succes);
}

void FenetreCalibrage::actualiserApercu()
{
    switch (modeActuel) {
        case ModeCalibrage::SIMPLE: {
            // Mode classique monochrome
            ImagePGM imageAffichee = imageActuelle;
            if (checkInverser->isChecked()) {
                imageAffichee = inverserCouleurs(imageAffichee);
            }
            contenuSimple = QString::fromStdString(genererAsciiArt(imageAffichee, paletteActuelle));
            apercuEstHtml = false;
            apercuColonnes = imageActuelle.largeur;
            apercuLignes = (imageActuelle.hauteur + 1) / 2;  // une ligne sur deux
            break;
        }

        case ModeCalibrage::COULEUR_1CARA: {
            // Mode couleur mono-caractère
            if (!imageCouleurChargee) {
                contenuSimple = tr("Chargement de l'image couleur...");
                apercuEstHtml = false;
                apercuColonnes = 0;
                apercuLignes = 0;
                break;
            }

            // Récupérer le caractère
            QString caractere;
            if (!lineCaractereCustom->text().isEmpty()) {
                // Caractère personnalisé prioritaire
                caractere = lineCaractereCustom->text();
            } else {
                // Caractère du combo (extraire le premier char)
                QString comboText = comboCaractere->currentText();
                if (comboText.length() > 0) {
                    caractere = QString(comboText[0]);
                } else {
                    caractere = "#";
                }
            }

            // Récupérer la palette couleur (correspondance centralisée)
            int paletteIndex = comboPaletteCouleur1->currentIndex();
            PaletteCouleur paletteCoul = paletteCouleur1ParIndex(paletteIndex);

            // Note informative pour les très grandes palettes (512 = idx 6, 1024 = idx 7).
            // Grâce au k-d tree, elles restent rapides : simple heads-up, plus d'alerte "crash".
            if (paletteIndex >= 6) lblWarningCouleur1->setText(tr("⚠ Calcul intensif en cours..."));
            else                   lblWarningCouleur1->clear();

            // Préparer le job et déléguer le calcul (lourd) à un thread de travail.
            ApercuJob job;
            job.mode = ModeCalibrage::COULEUR_1CARA;
            job.imageCouleur = imageCouleur;
            job.palette = paletteCoul;
            job.caractere = caractere.toStdString();
            job.inverser = checkInverserCouleur1->isChecked();

            // Génération synchrone (le k-d tree la rend rapide) : plus de thread ni de barre.
            ApercuResultat res = genererCorpsCouleur(job);
            contenuHtmlCorps = res.corps;
            apercuEstHtml = true;
            apercuColonnes = res.colonnes;
            apercuLignes = res.lignes;
            break;
        }

        case ModeCalibrage::COULEUR_MULTI: {
            // Mode couleur multi-caractères
            if (!imageCouleurChargee) {
                contenuSimple = tr("Chargement de l'image couleur...");
                apercuEstHtml = false;
                apercuColonnes = 0;
                apercuLignes = 0;
                break;
            }

            // Récupérer la palette ASCII (correspondance centralisée)
            int asciiIndex = comboPaletteAscii->currentIndex();
            std::vector<std::string> paletteAscii = paletteAsciiParIndex(asciiIndex);

            // Récupérer la palette couleur (correspondance centralisée)
            int paletteIndex = comboPaletteCouleurMulti->currentIndex();
            PaletteCouleur paletteCoul = paletteCouleurMultiParIndex(
                paletteIndex, spinRed->value(), spinGreen->value(), spinBlue->value());

            // Note informative pour les très grandes palettes (512 = idx 7, 1024 = idx 8).
            // Grâce au k-d tree, elles restent rapides : simple heads-up, plus d'alerte "crash".
            if (paletteIndex >= 7) lblWarningCouleurMulti->setText(tr("⚠ Calcul intensif en cours..."));
            else                   lblWarningCouleurMulti->clear();

            // Assigner la palette ASCII à la palette couleur
            paletteCoul.caracteres = paletteAscii;

            // Préparer le job et déléguer le calcul (lourd) à un thread de travail.
            // imageActuelle (PGM) sert au choix du caractère, imageCouleur (RGB) à la couleur.
            ApercuJob job;
            job.mode = ModeCalibrage::COULEUR_MULTI;
            job.imageCouleur = imageCouleur;
            job.imagePGM = imageActuelle;
            job.palette = paletteCoul;       // contient déjà caracteres = paletteAscii
            job.inverser = checkInverserCouleurMulti->isChecked();

            // Génération synchrone (le k-d tree la rend rapide) : plus de thread ni de barre.
            ApercuResultat res = genererCorpsCouleur(job);
            contenuHtmlCorps = res.corps;
            apercuEstHtml = true;
            apercuColonnes = res.colonnes;
            apercuLignes = res.lignes;
            break;
        }
    }

    // Applique l'aperçu généré (auto-ajustement de la police)
    appliquerApercu();
}

// Calcule la taille de police (en pixels) pour que l'art tienne entièrement dans
// la zone d'aperçu, aussi grand que possible. Retourne une valeur par défaut si
// les dimensions ou la zone ne sont pas exploitables.
int FenetreCalibrage::calculerTaillePolice(int colonnes, int lignes) const
{
    if (colonnes <= 0 || lignes <= 0) {
        return 14;  // contenu texte simple (message) : taille lisible par défaut
    }

    const QSize dispo = textApercu->viewport()->size();
    const int largeurDispo = dispo.width() - 12;   // marges de sécurité
    const int hauteurDispo = dispo.height() - 12;
    if (largeurDispo < 8 || hauteurDispo < 8) {
        return 8;  // zone pas encore dimensionnée (avant affichage)
    }

    int meilleure = 1;
    // Police monospace : on cherche la plus grande taille qui rentre.
    for (int taille = 1; taille <= 48; ++taille) {
        QFont f("Courier New");
        f.setPixelSize(taille);
        const QFontMetrics fm(f);
        const int largeurCar = fm.horizontalAdvance(QLatin1Char('M'));
        const int hauteurLigne = fm.height();
        if (largeurCar <= 0 || hauteurLigne <= 0) continue;

        if (colonnes * largeurCar <= largeurDispo && lignes * hauteurLigne <= hauteurDispo) {
            meilleure = taille;  // ça rentre encore, on tente plus grand
        } else {
            break;               // taille croissante : dès que ça déborde, on arrête
        }
    }
    return meilleure;
}

// Affiche le contenu d'aperçu déjà généré, en ajustant la taille de la police
// pour que l'art soit visible en entier et aussi grand que possible.
void FenetreCalibrage::appliquerApercu()
{
    const int px = calculerTaillePolice(apercuColonnes, apercuLignes);

    if (!apercuEstHtml) {
        // Texte brut (mode Simple ou message d'attente)
        QFont f("Courier New");
        f.setPixelSize(px);
        textApercu->clear();  // efface tout reste de mise en forme HTML
        textApercu->setFont(f);
        textApercu->setPlainText(contenuSimple);
    } else {
        // Modes couleur : reconstruire l'enveloppe HTML avec la taille ajustée.
        // (Pas de recalcul par pixel : on réutilise le corps déjà généré.)
        QFont f("Courier New");
        f.setPixelSize(px);
        const int hauteurLigne = QFontMetrics(f).height();

        QString html = QString::fromUtf8(
            "<html><head><style>"
            "body { background-color: black; margin: 0; padding: 8px; }"
            "pre { font-family: 'Courier New', monospace; font-size: %1px; line-height: %2px; color: white; }"
            "</style></head><body><pre>")
            .arg(px).arg(hauteurLigne)
            + contenuHtmlCorps
            + QString::fromUtf8("</pre></body></html>");

        textApercu->setHtml(html);
    }
}

// Ctrl + molette sur l'aperçu = redimensionner l'image (et non zoomer le texte).
bool FenetreCalibrage::eventFilter(QObject* obj, QEvent* event)
{
    if (event->type() == QEvent::Wheel) {
        QWheelEvent* wheel = static_cast<QWheelEvent*>(event);
        if (wheel->modifiers() & Qt::ControlModifier) {
            const int delta = wheel->angleDelta().y();
            if (delta != 0) {
                // Pas proportionnel (~5 % par cran) pour un ressenti régulier
                const int pas = std::max(1, spinLargeur->value() / 20);
                int nouvelle = spinLargeur->value() + (delta > 0 ? pas : -pas);
                nouvelle = std::max(spinLargeur->minimum(),
                                    std::min(spinLargeur->maximum(), nouvelle));
                spinLargeur->setValue(nouvelle);  // déclenche le redimensionnement + re-rendu
            }
            return true;  // consommer : empêche le zoom de texte intégré de QTextEdit
        }
    }
    return QWidget::eventFilter(obj, event);
}

// Réajuster l'aperçu quand la fenêtre est redimensionnée (garder l'art entier).
void FenetreCalibrage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (textApercu) {
        appliquerApercu();
    }
}

void FenetreCalibrage::onEnregistrer()
{
    QString nomBase = QFileInfo(cheminPGM).baseName();
    QString nomFichier;
    QString filtres;

    // Adapter le nom et les filtres selon le mode
    switch (modeActuel) {
        case ModeCalibrage::SIMPLE:
            nomFichier = QString("%1_ascii.txt").arg(nomBase);
            filtres = tr("Fichiers texte (*.txt);;Tous les fichiers (*)");
            break;

        case ModeCalibrage::COULEUR_1CARA:
        case ModeCalibrage::COULEUR_MULTI:
            nomFichier = QString("%1_ascii.html").arg(nomBase);
            // NB : « HTML » et « ANSI » doivent rester littéraux dans les traductions
            // (la détection d'extension fait selectedFilter.contains("ANSI"/"HTML")).
            filtres = tr("HTML (*.html);;ANSI (*.ansi);;Tous les fichiers (*)");
            break;
    }

    QString selectedFilter;
    nomFichier = QFileDialog::getSaveFileName(this,
        tr("Enregistrer l'ASCII Art"),
        QDir::homePath() + "/" + nomFichier,
        filtres,
        &selectedFilter);

    if (nomFichier.isEmpty()) {
        return;
    }

    // Adapter l'extension selon le filtre sélectionné pour les modes couleur
    if (modeActuel != ModeCalibrage::SIMPLE) {
        if (selectedFilter.contains("ANSI") && !nomFichier.endsWith(".ansi", Qt::CaseInsensitive)) {
            // Forcer l'extension .ansi si le filtre ANSI est sélectionné
            if (nomFichier.endsWith(".html", Qt::CaseInsensitive)) {
                nomFichier.chop(5);
            } else if (nomFichier.endsWith(".txt", Qt::CaseInsensitive)) {
                nomFichier.chop(4);
            }
            nomFichier += ".ansi";
        } else if (selectedFilter.contains("HTML") && !nomFichier.endsWith(".html", Qt::CaseInsensitive)) {
            // Forcer l'extension .html si le filtre HTML est sélectionné
            if (nomFichier.endsWith(".ansi", Qt::CaseInsensitive)) {
                nomFichier.chop(5);
            } else if (nomFichier.endsWith(".txt", Qt::CaseInsensitive)) {
                nomFichier.chop(4);
            }
            nomFichier += ".html";
        }
    }

    try {
        if (modeActuel == ModeCalibrage::SIMPLE) {
            // Mode classique : export TXT monochrome
            ImagePGM imageFinal = imageActuelle;
            if (checkInverser->isChecked()) {
                imageFinal = inverserCouleurs(imageFinal);
            }
            sauvegarderAsciiArt(imageFinal, paletteActuelle, nomFichier.toStdString());
        }
        else if (modeActuel == ModeCalibrage::COULEUR_1CARA) {
            // Mode couleur 1 cara : export HTML ou ANSI
            if (!imageCouleurChargee) {
                QMessageBox::warning(this, tr("Erreur"), tr("Image couleur non chargée"));
                return;
            }

            // Récupérer caractère et palette
            QString caractere;
            if (!lineCaractereCustom->text().isEmpty()) {
                caractere = lineCaractereCustom->text();
            } else {
                QString comboText = comboCaractere->currentText();
                caractere = (comboText.length() > 0) ? QString(comboText[0]) : "#";
            }

            // Correspondance centralisée (identique à l'aperçu : plus de décalage)
            PaletteCouleur paletteCoul = paletteCouleur1ParIndex(comboPaletteCouleur1->currentIndex());

            // Export selon l'extension
            if (nomFichier.endsWith(".ansi", Qt::CaseInsensitive)) {
                sauvegarderAsciiArtANSI(imageCouleur, paletteCoul, nomFichier.toStdString());
            } else {
                sauvegarderAsciiArtHTML(imageCouleur, paletteCoul, nomFichier.toStdString());
            }
        }
        else if (modeActuel == ModeCalibrage::COULEUR_MULTI) {
            // Mode couleur multi : export HTML ou ANSI
            if (!imageCouleurChargee) {
                QMessageBox::warning(this, tr("Erreur"), tr("Image couleur non chargée"));
                return;
            }

            // Correspondances centralisées (identiques à l'aperçu : corrige l'ancien
            // bug où l'export multi n'avait que 5 palettes ASCII et un décalage couleur)
            std::vector<std::string> paletteAscii = paletteAsciiParIndex(comboPaletteAscii->currentIndex());
            PaletteCouleur paletteCoul = paletteCouleurMultiParIndex(
                comboPaletteCouleurMulti->currentIndex(),
                spinRed->value(), spinGreen->value(), spinBlue->value());

            paletteCoul.caracteres = paletteAscii;

            // Export selon l'extension
            if (nomFichier.endsWith(".ansi", Qt::CaseInsensitive)) {
                sauvegarderAsciiArtANSI(imageCouleur, paletteCoul, nomFichier.toStdString());
            } else {
                sauvegarderAsciiArtHTML(imageCouleur, paletteCoul, nomFichier.toStdString());
            }
        }

        QMessageBox::information(this, tr("Succès"),
            tr("ASCII Art enregistré avec succès :\n%1").arg(nomFichier));

        setStatut(tr("✓ Fichier enregistré : ") + QFileInfo(nomFichier).fileName(), Statut::Succes);

    }
    catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Erreur"),
            tr("Erreur lors de l'enregistrement : %1").arg(e.what()));
        setStatut(tr("✗ Erreur lors de l'enregistrement"), Statut::Erreur);
    }
}

// Copier le résultat ASCII dans le presse-papier selon le mode actif.
void FenetreCalibrage::onCopier()
{
    QClipboard* clipboard = QApplication::clipboard();

    if (modeActuel == ModeCalibrage::SIMPLE) {
        // Mode Simple : texte brut
        clipboard->setText(contenuSimple);
    }
    else {
        // Modes couleur : nécessite l'image couleur chargée
        if (!imageCouleurChargee) {
            QMessageBox::warning(this, tr("Copier"),
                tr("L'image couleur n'est pas encore chargée."));
            return;
        }
        // HTML coloré (collable dans un éditeur riche) + texte brut en repli
        // (les caractères sans couleur, tels qu'affichés dans l'aperçu).
        QMimeData* mime = new QMimeData();
        mime->setHtml(textApercu->toHtml());
        mime->setText(textApercu->toPlainText());
        clipboard->setMimeData(mime);
    }

    setStatut(tr("✓ Copié dans le presse-papier"), Statut::Succes);
}

void FenetreCalibrage::onInverser()
{
    imageActuelle = inverserCouleurs(imageActuelle);
    actualiserApercu();
}

void FenetreCalibrage::onRetour()
{
    emit retourChargement();
}

void FenetreCalibrage::onModeChange()
{
    int modeId = groupMode->checkedId();
    modeActuel = static_cast<ModeCalibrage>(modeId);

    // Changer le panel affiché
    stackedPanels->setCurrentIndex(static_cast<int>(modeActuel));

    // Lazy loading de l'image couleur
    if ((modeActuel == ModeCalibrage::COULEUR_1CARA || modeActuel == ModeCalibrage::COULEUR_MULTI) 
        && !imageCouleurChargee) {
        try {
            setStatut(tr("⏳ Chargement de l'image couleur..."), Statut::EnCours);
            QApplication::processEvents();

            imageCouleurOriginale = chargerImageCouleur(cheminImageOriginale.toStdString(), true);
            
            // Redimensionner l'image couleur pour correspondre aux dimensions actuelles
            imageCouleur = redimensionnerImageCouleur(imageCouleurOriginale, imageActuelle.largeur, imageActuelle.hauteur);
            
            imageCouleurChargee = true;

            setStatut(tr("✓ Image couleur chargée"), Statut::Succes);
        }
        catch (const std::exception& e) {
            QMessageBox::critical(this, tr("Erreur"),
                tr("Impossible de charger l'image couleur : %1").arg(e.what()));
            // Revenir au mode Simple
            radioSimple->setChecked(true);
            modeActuel = ModeCalibrage::SIMPLE;
            stackedPanels->setCurrentIndex(0);
            return;
        }
    }

    // Actualiser l'aperçu
    actualiserApercu();
}