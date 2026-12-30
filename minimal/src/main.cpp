#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <string>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace LayerOrganizer {

enum class GlowSubtype {
    None,
    FloorOrEdge,
    Circular
};

enum class TriggerMode {
    Grouped,   // Triggers juntos por función
    Separated  // Triggers aislados por tipo (ej. Stop vs Move)
};

struct OrganizerState {
    bool respectManualLayers = true;
    TriggerMode triggerMode = TriggerMode::Grouped;
    std::unordered_map<int, std::string> customLayerNames;

    std::string getLayerName(int layerId) const {
        if (auto it = customLayerNames.find(layerId); it != customLayerNames.end() && !it->second.empty()) {
            return it->second;
        }
        return fmt::format("Capa {}", layerId);
    }

    void setLayerName(int layerId, std::string name) {
        if (name.empty()) {
            customLayerNames.erase(layerId);
        } else {
            customLayerNames[layerId] = std::move(name);
        }
    }
};

struct TriggerHelpEntry {
    const char* name;
    const char* summary;
    const char* keyField;
};

constexpr std::array<TriggerHelpEntry, 5> TRIGGER_HELP = {{
    { "Move",   "Desplaza objetos a una posición relativa.", "Target ID, X/Y, Duración" },
    { "Alpha",  "Cambia opacidad de grupo o canal.",        "Group ID, Opacidad, Fade" },
    { "Toggle", "Activa o desactiva un grupo al instante.",  "Group ID, Activate" },
    { "Pulse",  "Destello temporal de color o HSV.",        "Target ID, Fade In/Out" },
    { "Spawn",  "Dispara otro grupo tras un retardo.",      "Group ID, Delay" },
}};

// Clasificación base (ajustar IDs reales según versión de GD / bindings)
inline GlowSubtype classifyGlowId(int objId) {
    (void)objId;
    return GlowSubtype::None;
}

inline int recommendedLayerForObject(int objId, const OrganizerState& state) {
    (void)state;
    // Ejemplo de mapeo inicial:
    // Bloques base -> 1, Pinchos -> 2, Glow piso -> 3, Glow circular -> 4, Triggers -> 9
    if (objId == 0) return 0;
    return 1;
}

class OrganizerPopup : public geode::Popup {
protected:
    OrganizerState* m_state = nullptr;
    int m_currentLayer = 0;
    CCLabelBMFont* m_modeLabel = nullptr;

    bool init(OrganizerState* state, int currentLayer) {
        if (!Popup::init(310.f, 220.f)) return false;
        m_state = state;
        m_currentLayer = currentLayer;

        this->setTitle("Organizador de Capas");

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        // Botón de ayuda (?)
        auto helpSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        if (!helpSpr) helpSpr = CCSprite::create("GJ_infoIcon_001.png");
        auto helpBtn = CCMenuItemSpriteExtra::create(
            helpSpr, this, menu_selector(OrganizerPopup::onOpenHelp)
        );
        helpBtn->setPosition({285.f, 195.f});
        menu->addChild(helpBtn);

        // Toggle: Respetar capas manuales
        auto respectBtn = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(OrganizerPopup::onToggleRespectManual), 0.75f
        );
        respectBtn->toggle(m_state->respectManualLayers);
        respectBtn->setPosition({35.f, 155.f});
        menu->addChild(respectBtn);

        auto respectLbl = CCLabelBMFont::create("No pisar capas manuales", "bigFont.fnt");
        respectLbl->setScale(0.42f);
        respectLbl->setAnchorPoint({0.f, 0.5f});
        respectLbl->setPosition({58.f, 155.f});
        m_mainLayer->addChild(respectLbl);

        // Triggers: Juntos / Separados
        auto groupedBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Juntos", "goldFont.fnt", "GJ_button_01.png", 0.7f),
            this, menu_selector(OrganizerPopup::onTriggersGrouped)
        );
        groupedBtn->setPosition({95.f, 108.f});
        menu->addChild(groupedBtn);

        auto sepBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Separados", "goldFont.fnt", "GJ_button_01.png", 0.7f),
            this, menu_selector(OrganizerPopup::onTriggersSeparated)
        );
        sepBtn->setPosition({210.f, 108.f});
        menu->addChild(sepBtn);

        m_modeLabel = CCLabelBMFont::create("", "chatFont.fnt");
        m_modeLabel->setScale(0.65f);
        m_modeLabel->setPosition({155.f, 76.f});
        m_mainLayer->addChild(m_modeLabel);
        refreshModeLabel();

        // Auto-ordenar selección (gancho)
        auto sortBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Auto-ordenar selección", "goldFont.fnt", "GJ_button_02.png", 0.75f),
            this, menu_selector(OrganizerPopup::onSortSelection)
        );
        sortBtn->setPosition({155.f, 38.f});
        menu->addChild(sortBtn);

        return true;
    }

    void refreshModeLabel() {
        if (!m_modeLabel || !m_state) return;
        const char* txt = (m_state->triggerMode == TriggerMode::Grouped)
            ? "Triggers: Juntos (por función)"
            : "Triggers: Separados (por tipo)";
        m_modeLabel->setString(txt);
    }

    void onToggleRespectManual(CCObject*) {
        if (!m_state) return;
        m_state->respectManualLayers = !m_state->respectManualLayers;
    }

    void onTriggersGrouped(CCObject*) {
        if (!m_state) return;
        m_state->triggerMode = TriggerMode::Grouped;
        refreshModeLabel();
        FLAlertLayer::create("Triggers", "Modo <cg>Juntos</c> activado.", "OK")->show();
    }

    void onTriggersSeparated(CCObject*) {
        if (!m_state) return;
        m_state->triggerMode = TriggerMode::Separated;
        refreshModeLabel();
        FLAlertLayer::create("Triggers", "Modo <cy>Separados</c> activado.", "OK")->show();
    }

    void onSortSelection(CCObject*) {
        // TODO: Leer objetos seleccionados en EditorUI y reasignar capa respetando m_state->respectManualLayers
        FLAlertLayer::create(
            "Auto-ordenar",
            fmt::format("Listo para ordenar desde capa {} (respetar manual: {}).",
                m_currentLayer, m_state->respectManualLayers ? "sí" : "no").c_str(),
            "OK"
        )->show();
    }

    void onOpenHelp(CCObject*) {
        std::string body;
        for (const auto& entry : TRIGGER_HELP) {
            body += fmt::format("- <cy>{}</c>: {} ({})\n", entry.name, entry.summary, entry.keyField);
        }
        FLAlertLayer::create("Guía de Triggers", body.c_str(), "Cerrar")->show();
    }

public:
    static OrganizerPopup* create(OrganizerState* state, int currentLayer) {
        auto ret = new OrganizerPopup();
        if (ret && ret->init(state, currentLayer)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

struct Fields {
    OrganizerState state;
    CCLabelBMFont* layerNameLabel = nullptr;
};

} // namespace LayerOrganizer

class $modify(MyEditorUI, EditorUI) {
    struct Fields {
        LayerOrganizer::OrganizerState state;
        CCLabelBMFont* layerNameLabel = nullptr;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // TODO: Ubicar el ancla real de flechas/capa en tu versión de Geode/GD.
        // 1) Botón de organizar capas a la izquierda de las flechas.
        auto btnSpr = CCSprite::createWithSpriteFrameName("edit_eLayerBtn_001.png");
        if (!btnSpr) btnSpr = CCSprite::create("GJ_plusBtn_001.png");
        btnSpr->setScale(0.75f);

        auto openBtn = CCMenuItemSpriteExtra::create(
            btnSpr, this, menu_selector(MyEditorUI::onOpenLayerOrganizer)
        );
        openBtn->setID("layer-organizer-btn"_spr);

        if (auto menu = this->getChildByID("editor-layer-menu")) {
            openBtn->setPosition({-36.f, 0.f});
            menu->addChild(openBtn);

            // 2) Etiqueta de nombre de capa debajo de las flechas (recortada si es larga)
            auto lbl = CCLabelBMFont::create(
                m_fields->state.getLayerName(0).c_str(), "chatFont.fnt"
            );
            lbl->setScale(0.55f);
            lbl->setPosition({0.f, -26.f});
            lbl->setID("layer-organizer-name"_spr);
            menu->addChild(lbl);
            m_fields->layerNameLabel = lbl;
        }

        return true;
    }

    void onOpenLayerOrganizer(CCObject*) {
        int currentLayer = 0; // TODO: obtener capa activa real del editor
        if (auto popup = LayerOrganizer::OrganizerPopup::create(&m_fields->state, currentLayer)) {
            popup->show();
        }
    }
};
