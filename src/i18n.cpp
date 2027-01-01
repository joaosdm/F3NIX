#include "i18n.h"

namespace FenixI18n {

static Language::Value g_lang = Language::PT_BR;

static const char* kStrings[Language::Count][Key::Count] = {
    // EN
    {
        "Games", "Emulators", "Play", "Fan", "Options", "Settings", "Back", "Confirm", "Cancel",
        "Apps & Services", "F3NIX Cloud", "Uninstall this title?",
        "F3NIX Active  |  LiveBlock ON",
        "F3NIX Active  |  LiveBlock OFF",
        "Launch Orbita",
        "Orbita is third-party software (x360.pistatrack.com). F3NIX is not responsible for service issues.",
        "File Manager", "F3NIX Cloud", "Stream Play",
        "Copy", "Paste", "Delete", "Open",
        "Download", "Refresh", "Cloud offline or unavailable",
        "Connect", "Disconnect", "Connected", "Ready to connect",
        // Extended
        "CONTINUE PLAYING", "READY TO PLAY", "Apps & Services",
        "No titles found", "Press LB / RB to switch category or rescan in Settings",
        "Internal HDD", "USB 0", "Compatibility",
        "This folder is empty.", "Selected Item",
        "Folder", "Executable", "File", "Free Space", "Switch Drive", "Launch",
        "General", "Console Health", "Library", "Network & Cloud", "Security & About",
        "Advanced Mode", "Console Status", "Rescan Library", "Update HD Artwork", "Open F3NIX Store",
        "ONLINE", "OFFLINE",
        "Details", "Install", "INSTALLED", "AVAILABLE", "No packages in this category.",
        "Featured", "Homebrew", "Translations", "Utilities", "Installed Apps",
        "No files in this cloud folder.", "Personal Cloud Storage", "Saves to F3NIX Downloads",
        "Screenshot saved",
        "Edit Title Name", "Refresh Cover & Backdrop", "Hide Title", "System Settings", "Uninstall Title",
        "Select", "Close"
    },
    // PT_BR
    {
        "Jogos", "Emuladores", "Jogar", "Cooler", "Opcoes", "Configuracoes", "Voltar", "Confirmar", "Cancelar",
        "Apps e servicos", "F3NIX Cloud", "Desinstalar este jogo?",
        "F3NIX Ativo  |  LiveBlock Ativo",
        "F3NIX Ativo  |  LiveBlock Inativo",
        "Abrir Orbita",
        "Orbita e software de terceiros (x360.pistatrack.com). O F3NIX nao se responsabiliza por falhas.",
        "Gerenciador de Arquivos", "F3NIX Cloud", "Stream Play",
        "Copiar", "Colar", "Excluir", "Abrir",
        "Baixar", "Atualizar", "Nuvem indisponivel ou offline",
        "Conectar", "Desconectar", "Conectado", "Pronto para conectar",
        // Extended
        "CONTINUAR JOGANDO", "PRONTO PARA JOGAR", "Apps e servicos",
        "Nenhum titulo encontrado", "Pressione LB / RB para trocar a aba ou reescanear em Configuracoes",
        "HD Interno", "USB 0", "Compatibilidade",
        "Esta pasta esta vazia.", "Item Selecionado",
        "Pasta", "Executavel", "Arquivo", "Espaco Livre", "Trocar Unidade", "Executar",
        "Geral", "Saude do Console", "Biblioteca", "Rede e Cloud", "Seguranca e Sobre",
        "Modo Avancado", "Status do Console", "Reescanear Biblioteca", "Atualizar Capas HD", "Abrir F3NIX Store",
        "ONLINE", "OFFLINE",
        "Detalhes", "Instalar", "INSTALADO", "DISPONIVEL", "Nenhum pacote nesta categoria.",
        "Destaques", "Homebrew", "Traducoes", "Utilitarios", "Instalados",
        "Nenhum arquivo nesta pasta na nuvem.", "Armazenamento em Nuvem", "Salva em Downloads do F3NIX",
        "Screenshot salvo",
        "Editar Nome", "Atualizar Capa e Fundo", "Ocultar Titulo", "Configuracoes", "Desinstalar Jogo",
        "Selecionar", "Fechar"
    },
    // ES
    {
        "Juegos", "Emuladores", "Jugar", "Ventilador", "Opciones", "Ajustes", "Volver", "Confirmar", "Cancelar",
        "Apps y servicios", "F3NIX Cloud", "Desinstalar este titulo?",
        "F3NIX Activo  |  LiveBlock ON",
        "F3NIX Activo  |  LiveBlock OFF",
        "Abrir Orbita",
        "Orbita es software de terceros (x360.pistatrack.com). F3NIX no se responsabiliza por fallos.",
        "Gestor de Archivos", "F3NIX Cloud", "Stream Play",
        "Copiar", "Pegar", "Eliminar", "Abrir",
        "Descargar", "Actualizar", "Nube sin conexion o desactivada",
        "Conectar", "Desconectar", "Conectado", "Listo para conectar",
        // Extended
        "CONTINUAR JUGANDO", "LISTO PARA JUGAR", "Apps y servicios",
        "Sin titulos", "Pulsa LB / RB para cambiar de categoria",
        "Disco Interno", "USB 0", "Compatibilidad",
        "Esta carpeta esta vacia.", "Elemento Seleccionado",
        "Carpeta", "Ejecutable", "Archivo", "Espacio Libre", "Cambiar Unidad", "Ejecutar",
        "General", "Salud de Consola", "Biblioteca", "Red y Cloud", "Seguridad y Acerca",
        "Modo Avanzado", "Estado de Consola", "Reescanear Biblioteca", "Actualizar Caratulas", "Abrir F3NIX Store",
        "EN LINEA", "SIN CONEXION",
        "Detalles", "Instalar", "INSTALADO", "DISPONIBLE", "No hay paquetes en esta categoria.",
        "Destacados", "Homebrew", "Traducciones", "Utilidades", "Instalados",
        "No hay archivos en esta carpeta.", "Nube Personal", "Guarda en Descargas F3NIX",
        "Captura guardada",
        "Editar Nombre", "Actualizar Arte", "Ocultar Titulo", "Ajustes", "Desinstalar",
        "Seleccionar", "Cerrar"
    },
    // FR
    {
        "Jeux", "Emulateurs", "Jouer", "Ventilateur", "Options", "Parametres", "Retour", "Confirmer", "Annuler",
        "Apps et services", "F3NIX Cloud", "Desinstaller ce titre?",
        "F3NIX Actif  |  LiveBlock ON",
        "F3NIX Actif  |  LiveBlock OFF",
        "Lancer Orbita",
        "Orbita est un logiciel tiers (x360.pistatrack.com). F3NIX n'est pas responsable des pannes.",
        "Gestionnaire de Fichiers", "F3NIX Cloud", "Stream Play",
        "Copier", "Coller", "Supprimer", "Ouvrir",
        "Telecharger", "Actualiser", "Cloud hors ligne ou desactive",
        "Connecter", "Deconnecter", "Connecte", "Pret a connecter",
        // Extended
        "CONTINUER A JOUER", "PRET A JOUER", "Apps et services",
        "Aucun titre trouve", "Appuyez sur LB / RB pour changer de categorie",
        "Disque Interne", "USB 0", "Compatibilite",
        "Ce dossier est vide.", "Element Selectionne",
        "Dossier", "Executable", "Fichier", "Espace Libre", "Changer Lecteur", "Lancer",
        "General", "Sante Console", "Bibliotheque", "Reseau et Cloud", "Securite et A propos",
        "Mode Avance", "Etat de la Console", "Rescanner Bibliotheque", "Mettre a jour Jaquettes", "Ouvrir F3NIX Store",
        "EN LIGNE", "HORS LIGNE",
        "Details", "Installer", "INSTALLE", "DISPONIBLE", "Aucun paquet dans cette categorie.",
        "A la une", "Homebrew", "Traductions", "Utilitaires", "Installes",
        "Aucun fichier dans ce dossier.", "Stockage Cloud", "Enregistre dans F3NIX Downloads",
        "Capture enregistree",
        "Renommer", "Actualiser Jaquette", "Masquer", "Parametres", "Desinstaller",
        "Selectionner", "Fermer"
    }
};

void SetLanguage(Language::Value lang) {
    int idx = static_cast<int>(lang);
    if (idx >= 0 && idx < static_cast<int>(Language::Count)) {
        g_lang = lang;
    }
}

void SetLanguageByCode(const std::string& code) {
    if (code == "pt-BR" || code == "pt")      g_lang = Language::PT_BR;
    else if (code == "es" || code == "es-ES") g_lang = Language::ES;
    else if (code == "fr" || code == "fr-FR") g_lang = Language::FR;
    else                                      g_lang = Language::EN;
}

Language::Value GetLanguage() {
    return g_lang;
}

const char* GetLanguageCode(Language::Value lang) {
    switch (lang) {
        case Language::EN:    return "en";
        case Language::PT_BR: return "pt-BR";
        case Language::ES:    return "es";
        case Language::FR:    return "fr";
        default:              return "en";
    }
}

const char* GetLanguageLabel(Language::Value lang) {
    switch (lang) {
        case Language::EN:    return "English";
        case Language::PT_BR: return "Portugues (BR)";
        case Language::ES:    return "Espanol";
        case Language::FR:    return "Francais";
        default:              return "English";
    }
}

Language::Value CycleLanguage() {
    int next = (static_cast<int>(g_lang) + 1) % static_cast<int>(Language::Count);
    g_lang = static_cast<Language::Value>(next);
    return g_lang;
}

const char* Tr(Key::Value key) {
    return kStrings[static_cast<int>(g_lang)][static_cast<int>(key)];
}

} // namespace FenixI18n
