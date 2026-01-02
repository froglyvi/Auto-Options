#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/utils/cocos.hpp>

using namespace geode::prelude;

// Global setting toggle (kept global for simple access between classes)
bool g_enableObjectSpawn = false;

// We modify LevelEditorLayer FIRST to add the helper method safely
class $modify(MyEditorLayer, LevelEditorLayer) {
    // Helper to check playback mode safely.
    // We add this new function so other classes can call it instead of accessing 'm_playbackMode' directly.
    bool isPlaying() {
        return m_playbackMode == PlaybackMode::Playing;
    }
};

class $modify(MyPlayerObject, PlayerObject) {
    // Logic moved inside the class to safely access protected members (m_editorEnabled)
    void placeCustomObject(int holdState) {
        if (!g_enableObjectSpawn || !this->m_editorEnabled)
            return;

        // FIX: Use GameManager to get the editor layer safely.
        // This avoids hooking "LevelEditorLayer::get()" which is broken/inlined on Windows.
        auto editor = GameManager::sharedState()->getEditorLayer();
        if (!editor) return;

        // FIX: Cast to our modified class to use the custom isPlaying() helper
        auto myEditor = static_cast<MyEditorLayer*>(editor);

        if (!myEditor || !myEditor->isPlaying())
            return;

        auto pos = this->getPosition();
        pos.y -= 90.f;

        // Retrieve the setting value
        int settingVal = Mod::get()->getSettingValue<int>("custom-setting-value");

        int playerNumber = 165;
        // Accessing protected member 'm_isSecondPlayer' is allowed here inside the modify class
        if (this->m_isSecondPlayer)
            playerNumber = 199;

        // Format the object string string
        std::string objStr = fmt::format(
            "1,2899,2,{},3,{},{},{}",
            pos.x, pos.y, playerNumber, holdState
        );

        if (settingVal > 0)
            objStr += fmt::format(",33,{}", settingVal);

        // Create the object
        editor->createObjectsFromString(objStr.c_str(), false, false);
    }

    bool pushButton(PlayerButton btn) {
        auto ret = PlayerObject::pushButton(btn);

        if (!m_editorEnabled || !g_enableObjectSpawn)
            return ret;

        auto editor = GameManager::sharedState()->getEditorLayer();
        if (!editor) return ret;

        // Check playing state safely
        if (!static_cast<MyEditorLayer*>(editor)->isPlaying())
            return ret;

        if (btn == PlayerButton::Jump)
            this->placeCustomObject(-1);

        return ret;
    }

    bool releaseButton(PlayerButton btn) {
        auto ret = PlayerObject::releaseButton(btn);

        if (!m_editorEnabled || !g_enableObjectSpawn)
            return ret;

        auto editor = GameManager::sharedState()->getEditorLayer();
        if (!editor) return ret;

        // Check playing state safely
        if (!static_cast<MyEditorLayer*>(editor)->isPlaying())
            return ret;

        if (btn == PlayerButton::Jump)
            this->placeCustomObject(1);

        return ret;
    }
};

class $modify(MyEditorUI, EditorUI) {
    // FIX: Use Geode 'Fields' instead of a global variable for the button.
    // This ensures the pointer is safely managed per-instance and prevents crashes on reload.
    struct Fields {
        CCMenuItemSpriteExtra* m_toggleBtn = nullptr;
    };

    void updateButtonState() {
        if (!m_fields->m_toggleBtn) return;

        auto spr = ButtonSprite::create(
            "Auto\nOptions",
            25,
            true,
            "bigFont.fnt",
            "GJ_button_01.png",
            40.f,
            0.6f
        );

        if (g_enableObjectSpawn)
            spr->setColor({255, 255, 255});
        else
            spr->setColor({100, 100, 100});

        m_fields->m_toggleBtn->setNormalImage(spr);
    }

    void onToggleButton(CCObject*) {
        g_enableObjectSpawn = !g_enableObjectSpawn;
        updateButtonState();
    }

    // FIX: This function runs every frame to check if we should hide the button.
    // We use this instead of hooking onPause/onPlaytest because those are broken on Windows.
    void visibilityUpdate(float dt) {
        if (!m_fields->m_toggleBtn) return;
        
        if (m_editorLayer) {
            // Cast m_editorLayer to our modified class to check isPlaying safely
            auto myEditor = static_cast<MyEditorLayer*>(m_editorLayer);
            if (myEditor && myEditor->isPlaying()) {
                m_fields->m_toggleBtn->setVisible(false);
                return;
            }
        }
        
        // If we are here, we are not playing, so show the button
        m_fields->m_toggleBtn->setVisible(true);
    }

    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor))
            return false;

        g_enableObjectSpawn = false;
        bool hideBtn = Mod::get()->getSettingValue<bool>("hideBtn");

        if (!hideBtn) {
            auto spr = ButtonSprite::create(
                "Auto\nOptions",
                25,
                true,
                "bigFont.fnt",
                "GJ_button_01.png",
                40.f,
                0.6f
            );
            spr->setColor({100, 100, 100});

            m_fields->m_toggleBtn = CCMenuItemSpriteExtra::create(
                spr,
                this,
                menu_selector(MyEditorUI::onToggleButton)
            );

            if (m_playtestBtn && m_playtestBtn->getParent()) {
                m_fields->m_toggleBtn->setPosition(
                    m_playtestBtn->getPosition() + ccp(70.f, 0.f)
                );
                m_playtestBtn->getParent()->addChild(m_fields->m_toggleBtn);
            }

            // Schedule our custom update function to run every frame
            this->schedule(schedule_selector(MyEditorUI::visibilityUpdate));
        } else {
            m_fields->m_toggleBtn = nullptr;
        }

        return true;
    }
};
