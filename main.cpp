// force et honneur pour ceux qui veulent reprendre ce code, j'ai fait de mon mieux :(
// questions ? corentinchitwood@gmail.com
#include "Img2txt/img2txt_20.h"
#include "Img2txt/FenetreChargement.h"
#include "version.h"
#include <QtWidgets/QApplication>
#include <QIcon>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    // Configuration des params de l'app
    app.setApplicationName(IMG2TXT_APP_NAME);
    app.setApplicationVersion(IMG2TXT_VERSION);
    app.setOrganizationName("Corentin");
    app.setOrganizationDomain("img2txt.app");
    app.setWindowIcon(QIcon(":/illustrations/app_icon.png"));

    // NOTE : Pas de chargement de traducteur ici : l'app démarre en français (langue
    // source). Un .qm n'est chargé que si l'utilisateur choisit une autre langue.

    // execution principale
    FenetreChargement::nettoyerFichiersTemporaires();
    Img2txt_20 window;
    window.show();
    int result = app.exec();    // Lancement de l'application
    FenetreChargement::nettoyerFichiersTemporaires();

    return result;
}