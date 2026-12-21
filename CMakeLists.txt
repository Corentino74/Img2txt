# CmakeLists.txt - Configuration de la compilation multi-plateformes pour Img2txt
cmake_minimum_required(VERSION 3.16)

# Versionnage et métadonnées de l'application
set(APP_VERSION_MAJOR 5)
set(APP_VERSION_MINOR 0)
set(APP_VERSION "${APP_VERSION_MAJOR}.${APP_VERSION_MINOR}")
set(APP_NAME "Img2txt")
set(APP_AUTHOR "Corentin Chitwood")
set(APP_COPYRIGHT "Copyright (C) 2026 ${APP_AUTHOR}")
set(APP_DESCRIPTION "Convertisseur d'images en ASCII Art")

project(${APP_NAME} VERSION ${APP_VERSION} LANGUAGES CXX)

# Génère version.h DIRECTEMENT depuis ces variables (pas de fichier template
# externe à conserver) : l'application lit la version depuis là, sans la coder en dur.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
"#pragma once
// Fichier GÉNÉRÉ par CMake — NE PAS éditer (version définie dans CMakeLists.txt).
#define IMG2TXT_APP_NAME      \"${APP_NAME}\"
#define IMG2TXT_VERSION       \"${APP_VERSION}\"
#define IMG2TXT_VERSION_MAJOR ${APP_VERSION_MAJOR}
#define IMG2TXT_VERSION_MINOR ${APP_VERSION_MINOR}
")

set(GENERATED_LICENSE "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt")
file(WRITE "${GENERATED_LICENSE}" [==[
MIT License

Copyright (c) 2025 Img2txt Contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
]==])

# Standard C++17 obligatoire
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC) #compilation sous Visual Studio
    add_compile_options(/W4 /utf-8)
else() 
    add_compile_options(-Wall -Wextra)
endif()

# CONFIGURATION Qt (AUTOMOC/AUTOUIC/AUTORCC)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}) # Permet de trouver les fichiers .ui à la racine

# Windows : si Qt n'est pas indiqué (CMAKE_PREFIX_PATH / Qt6_DIR), on prend le Qt le plus récent de C:/Qt adapté au compilateur
if(WIN32 AND NOT CMAKE_PREFIX_PATH AND NOT Qt6_DIR AND NOT DEFINED ENV{CMAKE_PREFIX_PATH} AND NOT DEFINED ENV{Qt6_DIR})
    if(MSVC)
        set(QT_KIT_PATTERN "msvc*_64")
    else()
        set(QT_KIT_PATTERN "mingw*_64")
    endif()
    file(GLOB QT_KITS_TROUVES LIST_DIRECTORIES true "C:/Qt/6.*/${QT_KIT_PATTERN}")
    if(QT_KITS_TROUVES)
        list(SORT QT_KITS_TROUVES COMPARE NATURAL ORDER DESCENDING)
        list(GET QT_KITS_TROUVES 0 QT_KIT_AUTO)
        list(APPEND CMAKE_PREFIX_PATH "${QT_KIT_AUTO}")
        message(STATUS "Qt détecté automatiquement : ${QT_KIT_AUTO}")
    endif()
endif()

# Recherche des composants Qt6 nécessaires
find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

# FICHIERS SOURCES DU PROJET
set(PROJECT_SOURCES
    main.cpp
    Img2txt/img2txt_20.cpp
    Img2txt/FenetreCalibrage.cpp
    Img2txt/FenetreChargement.cpp
    Img2txt/fonctions.cpp
    Img2txt/Traducteur.cpp
)

set(PROJECT_HEADERS
    Img2txt/img2txt_20.h
    Img2txt/FenetreCalibrage.h
    Img2txt/FenetreChargement.h
    Img2txt/fonctions.h
    Img2txt/Traducteur.h
    Img2txt/FenetreTraduisible.h
)

set(PROJECT_UI
    ${CMAKE_CURRENT_SOURCE_DIR}/Img2txt_20.ui
)

set(PROJECT_RESOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Img2txt_20.qrc
    ${CMAKE_CURRENT_SOURCE_DIR}/Img2txt_i18n.qrc   # traductions .qm embarquées (:/i18n/)
)

# CRÉATION DE L'EXÉCUTABLE // oh boy, my favorite :D 
set(EXECUTABLE_NAME "${APP_NAME}_V${APP_VERSION}")

# Création de l'exécutable à partir des sources, headers, UI et ressources
qt6_add_executable(${EXECUTABLE_NAME}
    ${PROJECT_SOURCES}
    ${PROJECT_HEADERS}
    ${PROJECT_UI}
    ${PROJECT_RESOURCES}
)

target_link_libraries(${EXECUTABLE_NAME} PRIVATE Qt6::Widgets)
target_include_directories(${EXECUTABLE_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}  # Permet de trouver stb_image.h à la racine
    ${CMAKE_CURRENT_SOURCE_DIR}/Img2txt
    ${CMAKE_CURRENT_BINARY_DIR}/generated  # version.h généré
)

# Configuration pour windows
if(WIN32)
    set_target_properties(${EXECUTABLE_NAME} PROPERTIES
        WIN32_EXECUTABLE $<CONFIG:Release>
    )
    
    # Ajouter le fichier de ressources Windows (.rc) pour l'icône et les métadonnées
    target_sources(${EXECUTABLE_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app_resources.rc
    )
endif()

# DÉPLOIEMENT AUTOMATIQUE (Windows)
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Release")
    # Trouver windeployqt
    find_program(WINDEPLOYQT_EXECUTABLE 
        NAMES windeployqt 
        PATHS ${Qt6_DIR}/../../../bin
    )
    
    if(WINDEPLOYQT_EXECUTABLE)
        # Déployer après la compilation
        add_custom_command(TARGET ${EXECUTABLE_NAME} POST_BUILD
            COMMAND ${WINDEPLOYQT_EXECUTABLE} 
                --no-translations 
                --no-system-d3d-compiler 
                --no-opengl-sw
                $<TARGET_FILE:${EXECUTABLE_NAME}>
            COMMENT "Déploiement des dépendances Qt..."
        )
    endif()
endif()

# === INSTALLATION (base commune pour ZIP, MSI et NSIS) ===
# On installe l'exe dans bin/ : le déploiement Qt place les DLLs au même endroit
set(CMAKE_INSTALL_BINDIR "bin")

install(TARGETS ${EXECUTABLE_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE  DESTINATION .
)

# Déploiement automatique des dépendances Qt (windeployqt sous Windows) DANS
# l'arbre d'installation : c'est ce qui rend le paquet autonome. Exécuté par
# `cmake --install` et par CPack, donc partagé par tous les formats (ZIP/MSI/NSIS).
qt_generate_deploy_app_script(
    TARGET ${EXECUTABLE_NAME}
    OUTPUT_SCRIPT QT_DEPLOY_SCRIPT
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${QT_DEPLOY_SCRIPT})

# Licence (générée) livrée avec l'application
install(FILES ${GENERATED_LICENSE} DESTINATION .)

# NETTOYAGE AUTOMATIQUE POST-BUILD ET OPTI (si Release sur Windows)
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Release")

    # Optimisations agressives
    target_compile_options(${EXECUTABLE_NAME} PRIVATE 
        /O2        # Optimisation max
        /GL        # Link-time optimization
        /Gy        # Function-level linking
    )
    
    target_link_options(${EXECUTABLE_NAME} PRIVATE
        /LTCG      # Link-time code generation
        /OPT:REF   # Éliminer code mort
        /OPT:ICF   # Fusionner fonctions identiques
    )

    add_custom_command(TARGET ${EXECUTABLE_NAME} POST_BUILD
        # Supprimer les fichiers de débogage
        COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:${EXECUTABLE_NAME}>/.qt"
        COMMAND ${CMAKE_COMMAND} -E remove "$<TARGET_FILE_DIR:${EXECUTABLE_NAME}>/*.pdb"
        COMMAND ${CMAKE_COMMAND} -E remove "$<TARGET_FILE_DIR:${EXECUTABLE_NAME}>/*.ilk"
        VERBATIM
    )
endif()

# OPTIMISATIONS DE COMPILATION (Release sur Windows)
# if(MSVC AND CMAKE_BUILD_TYPE STREQUAL "Release")
#    # Optimisations agressives
#    target_compile_options(${EXECUTABLE_NAME} PRIVATE 
#         /O2        # Optimisation max
#         /GL        # Link-time optimization
#         /Gy        # Function-level linking
#     )
    
#     target_link_options(${EXECUTABLE_NAME} PRIVATE
#         /LTCG      # Link-time code generation
#         /OPT:REF   # Éliminer code mort
#         /OPT:ICF   # Fusionner fonctions identiques
#     )
# endif()

# =====================================================================
# PACKAGING (CPack) — un seul `cpack` génère ZIP + MSI + NSIS,

# Métadonnées communes à tous les formats
set(CPACK_PACKAGE_NAME              "${APP_NAME}")
set(CPACK_PACKAGE_VENDOR           "${APP_AUTHOR}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${APP_DESCRIPTION}")
set(CPACK_PACKAGE_VERSION          "${APP_VERSION}")
set(CPACK_PACKAGE_VERSION_MAJOR    "${APP_VERSION_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR    "${APP_VERSION_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH    "0")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${APP_NAME}")
set(CPACK_PACKAGE_EXECUTABLES      "${EXECUTABLE_NAME}" "${APP_NAME}")
set(CPACK_PACKAGE_FILE_NAME        "${APP_NAME}-${APP_VERSION}-${CMAKE_SYSTEM_NAME}-x64")

# CPack/WIX exigent une licence en .txt (ou .rtf) : on utilise le fichier généré.
set(CPACK_RESOURCE_FILE_LICENSE "${GENERATED_LICENSE}")

if(WIN32)
    # Formats produits sous Windows
    set(CPACK_GENERATOR "ZIP;NSIS;WIX")

    # --- Installeur NSIS (.exe) ---
    set(CPACK_NSIS_DISPLAY_NAME       "${APP_NAME} ${APP_VERSION}")
    set(CPACK_NSIS_PACKAGE_NAME       "${APP_NAME} ${APP_VERSION}")
    set(CPACK_NSIS_INSTALLED_ICON_NAME "${EXECUTABLE_NAME}.exe")
    set(CPACK_NSIS_MUI_ICON           "${CMAKE_CURRENT_SOURCE_DIR}/app_icon.ico")
    set(CPACK_NSIS_MUI_UNIICON        "${CMAKE_CURRENT_SOURCE_DIR}/app_icon.ico")
    set(CPACK_NSIS_CONTACT            "corentinchitwood@gmail.com")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_MODIFY_PATH        OFF)

    # --- Installeur WIX (.msi) ---
    # GUID de mise à niveau STABLE : ne JAMAIS le changer, c'est lui qui permet
    # aux futurs MSI de mettre à jour proprement une version déjà installée.
    set(CPACK_WIX_UPGRADE_GUID        "A1B2C3D4-E5F6-4789-ABCD-1234567890AB")
    set(CPACK_WIX_PRODUCT_ICON        "${CMAKE_CURRENT_SOURCE_DIR}/app_icon.ico")
    set(CPACK_WIX_PROPERTY_ARPHELPLINK "https://github.com/Corentino74/Img2txt")
else()
    # Linux : archive portable (AppImage géré séparément si besoin)
    set(CPACK_GENERATOR "TGZ")
endif()

include(CPack)