#include "FenetreChargement.h"
#include "Traducteur.h"
#include <QGroupBox>
#include <QApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QSplitter>
#include <QTemporaryDir>
#include <QPainter>
#include <QPixmap>
#include <QIcon>

// drapeaux langues
static QIcon creerDrapeau(const QString& code)
{
    const int w = 24, h = 16;
    QPixmap pix(w, h);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, false);

    if (code == "fr") {
        // France : tricolore vertical bleu / blanc / rouge
        p.fillRect(0,        0, w / 3, h, QColor(0, 85, 164));
        p.fillRect(w / 3,    0, w / 3, h, Qt::white);
        p.fillRect(2 * w / 3,0, w - 2 * w / 3, h, QColor(239, 65, 53));
    }
    else if (code == "es") {
        // Mexique (simplifié, sans emblème central) : vert / blanc / rouge
        p.fillRect(0,        0, w / 3, h, QColor(0, 104, 71));
        p.fillRect(w / 3,    0, w / 3, h, Qt::white);
        p.fillRect(2 * w / 3,0, w - 2 * w / 3, h, QColor(206, 17, 38));
    }
    else if (code == "en") {
        // Royaume-Uni : Union Jack (version simplifiée mais reconnaissable)
        const QColor bleu(1, 33, 105), rouge(200, 16, 46);
        p.fillRect(0, 0, w, h, bleu);

        // Diagonales blanches (de coin à coin) puis rouges plus fines par-dessus
        QPen styloBlanc(Qt::white); styloBlanc.setWidth(4);
        p.setPen(styloBlanc);
        p.drawLine(0, 0, w, h);
        p.drawLine(w, 0, 0, h);
        QPen styloRouge(rouge); styloRouge.setWidth(2);
        p.setPen(styloRouge);
        p.drawLine(0, 0, w, h);
        p.drawLine(w, 0, 0, h);

        // Croix centrale : bande blanche large, puis bande rouge plus étroite
        p.fillRect(w / 2 - 3, 0, 6, h, Qt::white);   // vertical blanc
        p.fillRect(0, h / 2 - 3, w, 6, Qt::white);   // horizontal blanc
        p.fillRect(w / 2 - 1, 0, 3, h, rouge);       // vertical rouge
        p.fillRect(0, h / 2 - 1, w, 3, rouge);       // horizontal rouge
    }

    // Liseré pour détacher le drapeau du fond sombre du menu
    p.setPen(QColor(120, 120, 120));
    p.setBrush(Qt::NoBrush);
    p.drawRect(0, 0, w - 1, h - 1);
    p.end();

    return QIcon(pix);
}

FenetreChargement::FenetreChargement(QWidget* parent)
    : FenetreTraduisible(parent)
    , imageValide(false)
{
    // Activer le drag & drop
    setAcceptDrops(true);
    dossierTemp = creerDossierTemp();

    setupUI();
}

FenetreChargement::~FenetreChargement() {}

// Créer le dossier temporaire pour les PGM
QString FenetreChargement::creerDossierTemp()
{
    QString tempPath = QDir::tempPath() + "/img2txt";
    QDir().mkpath(tempPath);
    return tempPath;
}

// Nettoyer les fichiers temporaires (appelé au démarrage et à la fermeture)
void FenetreChargement::nettoyerFichiersTemporaires()
{
    QString tempPath = QDir::tempPath() + "/img2txt";
    QDir tempDir(tempPath);
    if (tempDir.exists()) {
        tempDir.removeRecursively();
    }
}

void FenetreChargement::setupUI()
{
    // Titre de fenêtre traduisible à chaud
    enregistrerTraduction([this]{
        setWindowTitle(tr("Img2txt V5.0 - Convertisseur d'images en ASCII Art"));
    });
    resize(900, 650);

    QVBoxLayout* layoutPrincipal = new QVBoxLayout(this);
    layoutPrincipal->setSpacing(0);
    layoutPrincipal->setContentsMargins(0, 0, 0, 0);

    // === BARRE DE LANGUE (en haut à droite) ===
    QWidget* barreLangue = new QWidget();
    barreLangue->setStyleSheet("background-color: #2B2B2B;");
    QHBoxLayout* layoutLangue = new QHBoxLayout(barreLangue);
    layoutLangue->setContentsMargins(10, 6, 10, 0);
    layoutLangue->addStretch();

    QLabel* lblLangue = new QLabel();
    lblLangue->setStyleSheet("color: #9E9E9E; padding-right: 6px;");
    enregistrerTraduction([lblLangue]{ lblLangue->setText(tr("Langue :")); });
    layoutLangue->addWidget(lblLangue);

    comboLangue = new QComboBox();
    comboLangue->setStyleSheet("QComboBox { background-color: #3C3F41; color: white; padding: 4px 8px; border: 1px solid #4A90E2; border-radius: 4px; }");
    comboLangue->setIconSize(QSize(24, 16));
    // Les noms de langues sont des endonymes (identiques quelle que soit la langue
    // de l'UI) : ils ne sont donc pas traduits. On stocke le code en donnée et on
    // ajoute un petit drapeau devant chaque langue.
    for (const QString& code : Traducteur::languesDisponibles()) {
        comboLangue->addItem(creerDrapeau(code), Traducteur::nomLangue(code), code);
    }
    // Pré-sélectionner la langue active SANS déclencher le slot (connexion après).
    int idxLangue = comboLangue->findData(Traducteur::instance()->langueActuelle());
    if (idxLangue >= 0) comboLangue->setCurrentIndex(idxLangue);
    connect(comboLangue, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &FenetreChargement::onLangueChangee);
    layoutLangue->addWidget(comboLangue);

    layoutPrincipal->addWidget(barreLangue);

    // === TITRE ===
    QLabel* titre = new QLabel(QString::fromUtf8("Img2txt V5.0"));  // marque (non traduite)
    titre->setAlignment(Qt::AlignCenter);
    titre->setStyleSheet("font-size: 18px; font-weight: bold; padding: 15px; background-color: #2B2B2B; color: white;");
    layoutPrincipal->addWidget(titre);

    // === ZONE CENTRALE: Preview + Aide ===
    QWidget* zoneCentrale = new QWidget();
    zoneCentrale->setStyleSheet("background-color: #2B2B2B;");
    QVBoxLayout* layoutCentral = new QVBoxLayout(zoneCentrale);
    layoutCentral->setSpacing(15);
    layoutCentral->setContentsMargins(20, 20, 20, 20);

    // Aide inline
    QLabel* lblAide = new QLabel();
    lblAide->setWordWrap(true);
    lblAide->setStyleSheet("padding: 15px; background-color: #3C3F41; border-radius: 5px;");
    enregistrerTraduction([lblAide]{
        lblAide->setText(tr(
            "<b style='color:#4A90E2;'>Guide rapide :</b><br>"
            "<span style='color:#9E9E9E;'>"
            "\u2022 Cliquez sur 'Charger' pour s\u00e9lectionner une image<br>"
            "\u2022 Ou glissez-d\u00e9posez un fichier dans la zone ci-dessous<br>"
            "\u2022 Formats support\u00e9s : PNG, JPG, JPEG, PGM<br>"
            "\u2022 Cliquez sur 'Convertir' pour ouvrir la fen\u00eatre de calibrage</span>"));
    });
    layoutCentral->addWidget(lblAide);

    // Zone de preview/drop
    lblPreview = new QLabel();
    lblPreview->setAlignment(Qt::AlignCenter);
    lblPreview->setStyleSheet("border: 2px dashed #4A90E2; background-color: #3C3F41; color: #9E9E9E;");
    lblPreview->setMinimumSize(500, 400);
    lblPreview->setScaledContents(false);
    // R\u00e9afficher l'invite de d\u00e9p\u00f4t (traduite) tant qu'aucune image n'est charg\u00e9e.
    enregistrerTraduction([this]{
        if (cheminImageOriginale.isEmpty()) resetPreview();
    });
    layoutCentral->addWidget(lblPreview, 1);

    // Info image
    lblInfo = new QLabel();
    lblInfo->setStyleSheet("padding: 10px; background-color: #3C3F41; color: white; border-radius: 5px;");
    lblInfo->setAlignment(Qt::AlignCenter);
    // Selon l'\u00e9tat : infos de l'image charg\u00e9e, sinon message \u00ab aucune image \u00bb.
    enregistrerTraduction([this]{
        if (imageValide) afficherInfoImage();
        else lblInfo->setText(tr("Aucune image charg\u00e9e"));
    });
    layoutCentral->addWidget(lblInfo);

    layoutPrincipal->addWidget(zoneCentrale, 1);

    // === BARRE DE STATUT ===
    lblStatut = new QLabel("");
    lblStatut->setStyleSheet("color: #27AE60; font-weight: bold; padding: 10px; background-color: #2B2B2B;");
    lblStatut->setAlignment(Qt::AlignCenter);
    layoutPrincipal->addWidget(lblStatut);

    // === BARRE DE BOUTONS EN BAS ===
    QWidget* barreBoutons = new QWidget();
    barreBoutons->setStyleSheet("background-color: #2B2B2B; padding: 10px;");
    QHBoxLayout* layoutBoutons = new QHBoxLayout(barreBoutons);
    layoutBoutons->setSpacing(10);

    // Bouton "Charger" - Charger une image ou un pgm
    btnCharger = new QPushButton();
    btnCharger->setIcon(QIcon(":/illustrations/folder.png"));
    btnCharger->setIconSize(QSize(32, 32));
    btnCharger->setMinimumHeight(50);
    btnCharger->setStyleSheet("QPushButton { background-color: #4A90E2; color: white; font-weight: bold; border-radius: 5px; text-align: left; padding-left: 10px; } QPushButton:hover { background-color: #357ABD; }");
    enregistrerTraduction([this]{ btnCharger->setText(tr("  Charger une image ou un pgm")); });
    connect(btnCharger, &QPushButton::clicked, this, &FenetreChargement::onChargerPGM);
    layoutBoutons->addWidget(btnCharger);

    // Bouton "Supprimer" - Supprimer l'image actuelle
    btnSupprimer = new QPushButton();
    btnSupprimer->setIcon(QIcon(":/illustrations/bin.png"));
    btnSupprimer->setIconSize(QSize(32, 32));
    btnSupprimer->setMinimumHeight(50);
    btnSupprimer->setEnabled(false);  // Désactivé par défaut
    btnSupprimer->setStyleSheet("QPushButton { background-color: #E74C3C; color: white; font-weight: bold; border-radius: 5px; text-align: left; padding-left: 10px; } QPushButton:hover { background-color: #C0392B; } QPushButton:disabled { background-color: #7F8C8D; }");
    enregistrerTraduction([this]{ btnSupprimer->setText(tr("  Supprimer l'image actuelle")); });
    connect(btnSupprimer, &QPushButton::clicked, this, &FenetreChargement::onSupprimer);
    layoutBoutons->addWidget(btnSupprimer);

    // Bouton "Convertir" - Ouvre FenetreCalibrage
    btnConvertir = new QPushButton();
    btnConvertir->setIcon(QIcon(":/illustrations/box.png"));
    btnConvertir->setIconSize(QSize(32, 32));
    btnConvertir->setMinimumHeight(50);
    btnConvertir->setEnabled(false);  // Désactivé par défaut
    btnConvertir->setStyleSheet("QPushButton { background-color: #27AE60; color: white; font-weight: bold; border-radius: 5px; text-align: left; padding-left: 10px; } QPushButton:hover { background-color: #229954; } QPushButton:disabled { background-color: #7F8C8D; }");
    enregistrerTraduction([this]{ btnConvertir->setText(tr("  Convertir")); });
    connect(btnConvertir, &QPushButton::clicked, this, &FenetreChargement::onConvertir);
    layoutBoutons->addWidget(btnConvertir);

    layoutPrincipal->addWidget(barreBoutons);
}

// Réinitialiser la preview (afficher le texte par défaut)
void FenetreChargement::resetPreview()
{
    lblPreview->clear();
    lblPreview->setText(tr("glissez-déposez votre image ici..."));
    lblPreview->setStyleSheet("border: 2px dashed #4A90E2; background-color: #3C3F41; color: #9E9E9E; font-size: 16px; font-style: italic;");
}

// Afficher la preview de l'image chargée
void FenetreChargement::afficherPreview()
{
    if (cheminImageOriginale.isEmpty()) {
        resetPreview();
        return;
    }

    QPixmap pixmap(cheminImageOriginale);
    if (pixmap.isNull()) {
        resetPreview();
        return;
    }

    // Redimensionner l'image pour qu'elle rentre dans le label tout en gardant le ratio
    QPixmap scaledPixmap = pixmap.scaled(lblPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    lblPreview->setPixmap(scaledPixmap);
    lblPreview->setStyleSheet("border: 2px solid #27AE60; background-color: #2B2B2B;");
}

// Charger une image (PNG/JPG/PGM)
void FenetreChargement::onChargerPGM()
{
    QString fichier = QFileDialog::getOpenFileName(this,
        tr("Sélectionner une image"),
        QDir::homePath(),
        tr("Images (*.png *.jpg *.jpeg *.pgm);;Fichiers PGM (*.pgm);;Images PNG/JPG (*.png *.jpg *.jpeg);;Tous les fichiers (*)"));

    if (fichier.isEmpty()) {
        return;
    }

    QString ext = QFileInfo(fichier).suffix().toLower();

    if (ext == "pgm") {
        // Charger directement le PGM
        try {
            imageChargee = lireFichierPGM(fichier.toStdString());
            cheminPGM = fichier;
            cheminImageOriginale = fichier;
            imageValide = true;

            afficherInfoImage();
            afficherPreview();
            btnSupprimer->setEnabled(true);
            btnConvertir->setEnabled(true);

            lblStatut->setText(tr("✓ Image PGM chargée avec succès"));
            lblStatut->setStyleSheet("color: #27AE60; font-weight: bold; padding: 10px; background-color: #2B2B2B;");

        }
        catch (const std::exception& e) {
            QMessageBox::critical(this, tr("Erreur"), tr("Erreur lors du chargement : %1").arg(e.what()));
            imageValide = false;
            btnSupprimer->setEnabled(false);
            btnConvertir->setEnabled(false);
        }
    }
    else {
        // Convertir PNG/JPG en PGM
        convertirEtChargerImage(fichier);
    }
}

// Supprimer l'image chargée
void FenetreChargement::onSupprimer()
{
    // Réinitialiser tout
    imageValide = false;
    cheminPGM.clear();
    cheminImageOriginale.clear();
    imageChargee = ImagePGM();

    // Reset UI
    resetPreview();
    lblInfo->setText(tr("Aucune image chargée"));
    lblStatut->setText(tr("Image supprimée"));
    lblStatut->setStyleSheet("color: #9E9E9E; font-weight: bold; padding: 10px; background-color: #2B2B2B;");

    btnSupprimer->setEnabled(false);
    btnConvertir->setEnabled(false);
}

// ✨ NOUVEAU: Convertir => Passage à la fenêtre de calibrage
void FenetreChargement::onConvertir()
{
    if (imageValide) {
        emit imagePGMChargee(imageChargee, cheminPGM, cheminImageOriginale);
    }
}

void FenetreChargement::afficherInfoImage()
{
    QString info = tr("<b>Image chargée :</b><br>"
        "Dimensions : %1 x %2 pixels<br>"
        "Fichier : %3")
        .arg(imageChargee.largeur)
        .arg(imageChargee.hauteur)
        .arg(QFileInfo(cheminImageOriginale).fileName());
    lblInfo->setText(info);
    lblInfo->setStyleSheet("padding: 10px; background-color: #3C3F41; color: white; border-radius: 5px;");
}

// Changement de langue via le sélecteur : applique la nouvelle langue, ce qui
// déclenche la retraduction à chaud de toutes les fenêtres (QEvent::LanguageChange).
void FenetreChargement::onLangueChangee(int index)
{
    const QString code = comboLangue->itemData(index).toString();
    if (!code.isEmpty()) {
        Traducteur::instance()->appliquerLangue(code);
    }
}

// Fonction utilitaire pour convertir et charger une image
void FenetreChargement::convertirEtChargerImage(const QString& cheminImage)
{
    try {
        lblStatut->setText(tr("⏳ Conversion en cours..."));
        lblStatut->setStyleSheet("color: #FFA500; font-weight: bold; padding: 10px; background-color: #2B2B2B;");
        QApplication::processEvents();

        // Charger l'image originale
        imageChargee = chargerImage(cheminImage.toStdString());
        cheminImageOriginale = cheminImage;

        // Sauvegarder dans le dossier temporaire au lieu de dossier images
        QFileInfo info(cheminImage);
        QString nomPGM = info.baseName() + ".pgm";
        cheminPGM = dossierTemp + "/" + nomPGM;
        sauvegarderEnPGM(imageChargee, cheminPGM.toStdString());

        imageValide = true;
        afficherInfoImage();
        afficherPreview();
        btnSupprimer->setEnabled(true);
        btnConvertir->setEnabled(true);

        lblStatut->setText(tr("✓ Image convertie : %1").arg(info.fileName()));
        lblStatut->setStyleSheet("color: #27AE60; font-weight: bold; padding: 10px; background-color: #2B2B2B;");

    }
    catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Erreur"), tr("Erreur : %1").arg(e.what()));
        imageValide = false;
        btnSupprimer->setEnabled(false);
        btnConvertir->setEnabled(false);
        lblStatut->setText(tr("✗ Échec de la conversion"));
        lblStatut->setStyleSheet("color: #E74C3C; font-weight: bold; padding: 10px; background-color: #2B2B2B;");
    }
}

// ✨ Gestion du drag & drop
void FenetreChargement::dragEnterEvent(QDragEnterEvent* event)
{
    // Accepter uniquement si l'événement contient des URLs de fichiers
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        lblPreview->setStyleSheet("border: 2px dashed #27AE60; background-color: #3C3F41; color: #27AE60; font-size: 16px; font-style: italic;");
        lblPreview->setText(tr("Déposez l'image ici !"));
    }
}

void FenetreChargement::dropEvent(QDropEvent* event)
{
    const QMimeData* mimeData = event->mimeData();

    if (mimeData->hasUrls()) {
        QList<QUrl> urls = mimeData->urls();
        if (!urls.isEmpty()) {
            QString cheminFichier = urls.first().toLocalFile();

            // Vérifier l'extension du fichier
            QString ext = QFileInfo(cheminFichier).suffix().toLower();

            if (ext == "pgm") {
                // Charger directement le PGM
                try {
                    imageChargee = lireFichierPGM(cheminFichier.toStdString());
                    cheminPGM = cheminFichier;
                    cheminImageOriginale = cheminFichier;
                    imageValide = true;

                    afficherInfoImage();
                    afficherPreview();
                    btnSupprimer->setEnabled(true);
                    btnConvertir->setEnabled(true);


                    lblStatut->setText(tr("✓ Image PGM chargée par drag & drop"));
                    lblStatut->setStyleSheet("color: #27AE60; font-weight: bold; padding: 10px; background-color: #2B2B2B;");

                }
                catch (const std::exception& e) {
                    QMessageBox::critical(this, tr("Erreur"), tr("Erreur : %1").arg(e.what()));
                    resetPreview();
                }
            }
            else if (ext == "png" || ext == "jpg" || ext == "jpeg") {
                // Convertir l'image
                convertirEtChargerImage(cheminFichier);
            }
            else {
                QMessageBox::warning(this, tr("Format non supporté"),
                    tr("Seuls les formats PNG, JPG, JPEG et PGM sont acceptés."));
                resetPreview();
            }
        }
        event->acceptProposedAction();
    }
}
