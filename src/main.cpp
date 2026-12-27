#include <Geode/Geode.hpp>
#include <Geode/modify/DemonFilterSelectLayer.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include "data.hpp"
#include "tiers.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    aredl::loadCache();
    aredl::refresh();
}

namespace {

constexpr int PER_PAGE = 10;
int s_openTier = -1; // tier the next LevelBrowserLayer should show

bool isExtreme(GJGameLevel* level) {
    return level && level->m_stars.value() == 10 && level->m_demon.value() > 0 && level->m_demonDifficulty == 6;
}

CCSize vanillaFaceSize() {
    if (auto face = CCSprite::createWithSpriteFrameName("diffIcon_10_btn_001.png")) return face->getContentSize();
    return {30.f, 30.f};
}

// Face, with optional lines under it. The node's origin is the CENTRE of the game's own face, so a bigger
// face grows evenly around it and stays in the middle of the rating fire.
CCNode* makeBadge(int tierIndex, float faceScale, bool showName, int rank = 0) {
    auto const& tier = tiers::ALL[tierIndex];
    auto const base = vanillaFaceSize();
    float const textScale = Mod::get()->getSettingValue<double>("text-scale");

    auto node = CCNode::create();
    CCSprite* face = tier.sprite
        ? CCSprite::create(fmt::format("{}/{}", Mod::get()->getID(), tier.sprite).c_str())
        : CCSprite::createWithSpriteFrameName("diffIcon_10_btn_001.png");
    if (!face) face = CCSprite::createWithSpriteFrameName("diffIcon_10_btn_001.png");
    face->setScale(faceScale * std::min(base.width / face->getContentWidth(), base.height / face->getContentHeight()));
    face->setPosition({0.f, 0.f});
    node->addChild(face);

    float y = -base.height * faceScale / 2 - 0.5f;
    std::vector<std::string> lines;
    if (showName) lines = {tier.name, "Demon"};
    if (rank > 0) lines.push_back(fmt::format("No. {}", rank));
    for (auto const& text : lines) {
        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->limitLabelWidth(base.width * 1.5f * textScale, 0.28f * textScale, 0.05f);
        label->setAnchorPoint({0.5f, 1.f});
        label->setPosition({0.f, y});
        node->addChild(label);
        y -= label->getScaledContentSize().height * 0.85f;
    }
    return node;
}

// Sits on the game's difficulty sprite and swaps what you see, keeping feature rings.
class Overlay : public CCNode {
    GJDifficultySprite* m_target = nullptr;
    int m_levelID = 0;
    int m_revision = -1;
    char const* m_offsetKey = "list-offset";

    void redraw() {
        m_revision = aredl::revision;
        this->removeAllChildren();
        int const position = aredl::positionOf(m_levelID);
        int const tier = tiers::indexFor(position);
        if (tier < 0) {
            // keep the old face hidden only while the very first download is running
            bool const waiting = aredl::ranks.empty() && aredl::fetching;
            m_target->setOpacity(waiting ? 0 : 255);
            return;
        }
        m_target->setOpacity(0);
        // lists show only the face (and the number, if you turn it on)
        bool const inList = std::string_view(m_offsetKey) == "list-offset";
        int const rank = inList && Mod::get()->getSettingValue<bool>("rank-in-lists") ? position : 0;
        auto badge = makeBadge(tier, Mod::get()->getSettingValue<double>("face-size"), !inList, rank);
        auto const size = m_target->getContentSize();
        // exactly where the game draws its face: at the top of the difficulty sprite
        float const offset = Mod::get()->getSettingValue<double>(m_offsetKey);
        badge->setPosition({size.width / 2, size.height - vanillaFaceSize().height / 2 + offset});
        this->addChild(badge);
    }

public:
    static void apply(GJDifficultySprite* target, GJGameLevel* level, bool enabled, char const* offsetKey) {
        if (!target) return;
        if (auto old = target->getChildByID("overlay"_spr)) {
            old->removeFromParent();
            target->setOpacity(255);
        }
        if (!enabled || !isExtreme(level)) return;
        auto node = new Overlay();
        node->init();
        node->autorelease();
        node->setID("overlay"_spr);
        node->m_target = target;
        node->m_offsetKey = offsetKey;
        node->m_levelID = level->m_levelID.value();
        target->addChild(node, 5);
        node->redraw();
        node->scheduleUpdate();
    }

    void update(float) override {
        if (m_revision != aredl::revision) redraw();
    }
};

GJDifficultySprite* findDifficulty(CCNode* root) {
    for (auto child : CCArrayExt<CCNode*>(root->getChildren())) {
        if (auto sprite = typeinfo_cast<GJDifficultySprite*>(child)) return sprite;
        if (auto found = findDifficulty(child)) return found;
    }
    return nullptr;
}

GJSearchObject* pageObject(int tier, int page) {
    auto const ids = aredl::levelsBetween(tiers::ALL[tier].first, tiers::ALL[tier].last);
    std::string query;
    for (size_t i = page * PER_PAGE; i < ids.size() && i < static_cast<size_t>((page + 1) * PER_PAGE); ++i) {
        if (!query.empty()) query += ',';
        query += std::to_string(ids[i]);
    }
    return GJSearchObject::create(SearchType::Type19, query);
}

int pageCount(int tier) {
    auto const count = aredl::levelsBetween(tiers::ALL[tier].first, tiers::ALL[tier].last).size();
    return static_cast<int>((count + PER_PAGE - 1) / PER_PAGE);
}

void openTier(int tier) {
    if (pageCount(tier) == 0) {
        aredl::refresh();
        FLAlertLayer::create("AREDL", "The list has not loaded yet, or has no levels in this rank. Try again in a moment.", "OK")->show();
        return;
    }
    s_openTier = tier;
    auto scene = CCScene::create();
    scene->addChild(LevelBrowserLayer::create(pageObject(tier, 0)));
    CCDirector::get()->pushScene(CCTransitionFade::create(0.5f, scene));
}

class RankPopup : public geode::Popup {
    Ref<DemonFilterSelectLayer> m_vanilla;

    bool init(DemonFilterSelectLayer* vanilla, float spacing) {
        float const column = std::clamp(spacing, 55.f, 80.f);
        if (!Popup::init(column * 5 + 40.f, 220.f)) return false;
        m_vanilla = vanilla;
        this->setTitle("Select AREDL Rank");

        float const width = m_mainLayer->getContentWidth();
        for (int i = 0; i < static_cast<int>(tiers::ALL.size()); ++i) {
            auto badge = makeBadge(i, 1.f, true);
            auto const face = vanillaFaceSize();
            auto holder = CCNode::create();
            holder->setContentSize({column - 4.f, face.height + 30.f});
            badge->setPosition({holder->getContentWidth() / 2, holder->getContentHeight() - face.height / 2});
            holder->addChild(badge);

            auto button = CCMenuItemExt::createSpriteExtra(holder, [this, i](auto) {
                Ref<DemonFilterSelectLayer> vanillaLayer = m_vanilla;
                this->onClose(nullptr);
                if (vanillaLayer) vanillaLayer->onClose(nullptr);
                openTier(i);
            });
            button->setPosition({width / 2 + (i % 5 - 2) * column, i < 5 ? 135.f : 55.f});
            m_buttonMenu->addChild(button);
        }
        return true;
    }

public:
    static RankPopup* create(DemonFilterSelectLayer* vanilla, float spacing) {
        auto popup = new RankPopup();
        if (popup->init(vanilla, spacing)) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

} // namespace

class $modify(LevelCell) {
    void loadCustomLevelCell() {
        LevelCell::loadCustomLevelCell();
        Overlay::apply(findDifficulty(this), m_level, Mod::get()->getSettingValue<bool>("in-lists"), "list-offset");
    }
};

class $modify(FacesInfoLayer, LevelInfoLayer) {
    struct Fields {
        CCLabelBMFont* rank = nullptr;
        std::unordered_map<CCNode*, float> moved; // node -> y after we moved it down
    };

    void applyFace() {
        Overlay::apply(m_difficultySprite, m_level, Mod::get()->getSettingValue<bool>("on-level-page"), "page-offset");
        placeRank(0.f);
    }

    // moves a node down once; if the game puts it back, moves it again
    void moveDown(CCNode* node, float amount) {
        if (!node) return;
        auto it = m_fields->moved.find(node);
        if (it != m_fields->moved.end() && std::abs(it->second - node->getPositionY()) < 0.01f) return;
        node->setPositionY(node->getPositionY() - amount);
        m_fields->moved[node] = node->getPositionY();
    }

    // "No. 46" directly under the star count
    void placeRank(float) {
        int const position = m_level ? aredl::positionOf(m_level->m_levelID.value()) : 0;
        bool const show = position > 0 && isExtreme(m_level) && m_starsLabel && m_difficultySprite
            && Mod::get()->getSettingValue<bool>("on-level-page")
            && Mod::get()->getSettingValue<bool>("rank-on-page");
        if (!show) {
            if (m_fields->rank) m_fields->rank->setVisible(false);
            return;
        }
        if (!m_fields->rank) {
            auto label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setID("rank"_spr);
            m_starsLabel->getParent()->addChild(label, m_starsLabel->getZOrder());
            m_fields->rank = label;
        }
        auto label = m_fields->rank;
        label->setVisible(true);
        label->setString(fmt::format("No. {}", position).c_str());
        label->setScale(0.3f * Mod::get()->getSettingValue<double>("text-scale"));
        float const height = label->getScaledContentSize().height;
        label->setPosition({
            m_difficultySprite->getPositionX(),
            m_starsLabel->getPositionY() - m_starsLabel->getScaledContentSize().height / 2 - height / 2
        });
        // make room for it
        moveDown(m_orbsIcon, height);
        moveDown(m_orbsLabel, height);
        if (m_coins) {
            for (auto coin : CCArrayExt<CCNode*>(m_coins)) moveDown(coin, height);
        }
    }

    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        applyFace();
        this->schedule(schedule_selector(FacesInfoLayer::placeRank));
        return true;
    }
    void levelDownloadFinished(GJGameLevel* level) {
        LevelInfoLayer::levelDownloadFinished(level);
        applyFace();
    }
    void levelUpdateFinished(GJGameLevel* level, UpdateResponse response) {
        LevelInfoLayer::levelUpdateFinished(level, response);
        applyFace();
    }
};

class $modify(LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        aredl::refresh(); // keep ranks current
        return true;
    }
};

class $modify(DemonFilterSelectLayer) {
    bool init() {
        if (!DemonFilterSelectLayer::init()) return false;
        if (!m_buttonMenu) return true;

        // the game's demon buttons are tagged 1 (easy) to 5 (extreme)
        auto extreme = m_buttonMenu->getChildByTag(5);
        auto insane = m_buttonMenu->getChildByTag(4);
        float spacing = 65.f;
        if (extreme && insane) spacing = std::abs(extreme->getPositionX() - insane->getPositionX());

        auto icon = CCSprite::createWithSpriteFrameName("GJ_plus2Btn_001.png");
        icon->setScale(0.7f);
        auto plus = CCMenuItemExt::createSpriteExtra(icon, [this, spacing](auto) {
            if (auto popup = RankPopup::create(this, spacing)) popup->show();
        });
        plus->setID("ranks-button"_spr);
        CCPoint position = {160.f, -40.f};
        if (extreme) {
            position = extreme->getPosition() + ccp(extreme->getContentWidth() / 2 + 6.f, extreme->getContentHeight() / 2 - 6.f);
        }
        plus->setPosition(position);
        m_buttonMenu->addChild(plus, 10);
        return true;
    }
};

class $modify(RankBrowser, LevelBrowserLayer) {
    struct Fields {
        int tier = -1;
        int page = 0;
        CCLabelBMFont* label = nullptr;
    };

    bool init(GJSearchObject* object) {
        int const tier = s_openTier;
        s_openTier = -1;
        if (!LevelBrowserLayer::init(object)) return false;
        if (tier < 0) return true;
        m_fields->tier = tier;

        auto const size = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 20);
        for (int direction : {-1, 1}) {
            auto arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
            arrow->setFlipX(direction > 0);
            auto button = CCMenuItemExt::createSpriteExtra(arrow, [this, direction](auto) { turnPage(direction); });
            button->setPosition({direction < 0 ? 24.f : size.width - 24.f, size.height / 2});
            menu->addChild(button);
        }
        auto label = CCLabelBMFont::create("", "goldFont.fnt");
        label->setScale(0.5f);
        label->setPosition({size.width / 2, 8.f});
        this->addChild(label, 20);
        m_fields->label = label;
        updateLabel();
        return true;
    }

    void updateLabel() {
        if (!m_fields->label) return;
        auto const text = fmt::format("{} Demon  -  page {} of {}",
            tiers::ALL[m_fields->tier].name, m_fields->page + 1, pageCount(m_fields->tier));
        m_fields->label->setString(text.c_str());
    }

    void turnPage(int direction) {
        int const pages = pageCount(m_fields->tier);
        if (pages == 0) return;
        m_fields->page = (m_fields->page + direction + pages) % pages;
        updateLabel();
        this->loadPage(pageObject(m_fields->tier, m_fields->page));
    }

    // the server returns levels in its own order; show them by AREDL rank
    void loadLevelsFinished(CCArray* levels, char const* key, int type) {
        if (m_fields->tier < 0 || !levels) return LevelBrowserLayer::loadLevelsFinished(levels, key, type);
        std::vector<GJGameLevel*> sorted;
        for (auto level : CCArrayExt<GJGameLevel*>(levels)) sorted.push_back(level);
        std::stable_sort(sorted.begin(), sorted.end(), [](GJGameLevel* a, GJGameLevel* b) {
            return aredl::positionOf(a->m_levelID.value()) < aredl::positionOf(b->m_levelID.value());
        });
        auto ordered = CCArray::create();
        for (auto level : sorted) ordered->addObject(level);
        LevelBrowserLayer::loadLevelsFinished(ordered, key, type);
    }
};
