#include "i18n.h"

namespace FenixI18n {

static Language g_lang = Language::EN;

static const char* kStrings[static_cast<int>(Language::Count)][static_cast<int>(Key::Count)] = {
    // EN — English
    {
        "Games",
        "Emulators",
        "Play",
        "Fan",
        "Options",
        "Settings",
        "Back",
        "Confirm",
        "Cancel",
        "Quick Access",
        "F3NIX Cloud",
        "Delete this app?",
        "F3NIX Unlock Active  |  LiveBlock ON",
        "F3NIX Unlock Active  |  LiveBlock OFF",
        "Launch Orbita",
        "Orbita is third-party software (x360.pistatrack.com). F3NIX is not responsible for service issues."
    },
    // PT_BR — Português (Brasil)
    {
        "Jogos",
        "Emuladores",
        "Jogar",
        "Cooler",
        "Opcoes",
        "Configuracoes",
        "Voltar",
        "Confirmar",
        "Cancelar",
        "Acesso rapido",
        "F3NIX Cloud",
        "Excluir este app?",
        "Desbloqueio F3NIX Ativo  |  LiveBlock ON",
        "Desbloqueio F3NIX Ativo  |  LiveBlock OFF",
        "Abrir Orbita",
        "Orbita e software de terceiros (x360.pistatrack.com). O F3NIX nao se responsabiliza por falhas."
    },
    // ES — Español
    {
        "Juegos",
        "Emuladores",
        "Jugar",
        "Ventilador",
        "Opciones",
        "Ajustes",
        "Volver",
        "Confirmar",
        "Cancelar",
        "Acceso rapido",
        "F3NIX Cloud",
        "Eliminar esta app?",
        "Desbloqueo F3NIX Activo  |  LiveBlock ON",
        "Desbloqueo F3NIX Activo  |  LiveBlock OFF",
        "Abrir Orbita",
        "Orbita es software de terceros (x360.pistatrack.com). F3NIX no se responsabiliza por fallos."
    },
    // FR — Français
    {
        "Jeux",
        "Emulateurs",
        "Jouer",
        "Ventilateur",
        "Options",
        "Parametres",
        "Retour",
        "Confirmer",
        "Annuler",
        "Acces rapide",
        "F3NIX Cloud",
        "Supprimer cette app?",
        "Deblocage F3NIX Actif  |  LiveBlock ON",
        "Deblocage F3NIX Actif  |  LiveBlock OFF",
        "Lancer Orbita",
        "Orbita est un logiciel tiers (x360.pistatrack.com). F3NIX n'est pas responsable des pannes."
    }
};

void SetLanguage(Language lang) {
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

Language GetLanguage() {
    return g_lang;
}

const char* GetLanguageCode(Language lang) {
    switch (lang) {
        case Language::EN:    return "en";
        case Language::PT_BR: return "pt-BR";
        case Language::ES:    return "es";
        case Language::FR:    return "fr";
        default:              return "en";
    }
}

const char* GetLanguageLabel(Language lang) {
    switch (lang) {
        case Language::EN:    return "English";
        case Language::PT_BR: return "Portugues (BR)";
        case Language::ES:    return "Espanol";
        case Language::FR:    return "Francais";
        default:              return "English";
    }
}

Language CycleLanguage() {
    int next = (static_cast<int>(g_lang) + 1) % static_cast<int>(Language::Count);
    g_lang = static_cast<Language>(next);
    return g_lang;
}

const char* Tr(Key key) {
    return kStrings[static_cast<int>(g_lang)][static_cast<int>(key)];
}

} // namespace FenixI18n
