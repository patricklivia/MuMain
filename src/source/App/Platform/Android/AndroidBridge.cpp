// MU Eminence Mobile: what the Android touch layer (GameActivity.java) needs to know about the game.
//
// The game thread refreshes a small snapshot once per frame (AndroidBridgeFrame); the Java UI thread
// reads it through the JNI functions below. Only plain atomics cross threads.

#include "stdafx.h"

#include "Camera/CameraProjection.h"
#include "Camera/CameraState.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInfomation.h"
#include "GameLogic/Automation/Attack.h"
#include "GameLogic/Automation/Skill.h"
#include "GameLogic/Combat/SkillExecution.h"
#include "GameLogic/Skills/SkillManager.h"
#include "MUHelper/MuHelper.h"
#include "UI/Core/WindowSystem.h"
#include "UI/HUD/Skills/SkillIconAtlas.h"
#include "Network/Server/WSclient.h"
#include <mutex>
#include <string>
#include "GameLogic/Items/ItemCategories.h"
#include "UI/HUD/ItemHotKey.h"
#include "UI/HUD/MainFrameWindow.h"
#include "UI/HUD/SkillList.h"
#include "UI/Inventory/InventoryCtrl.h"
#include "UI/Inventory/MyInventory.h"
#include "Scenes/SceneCore.h"
#include "UI/Core/WindowSystem.h"

#include <atomic>
#include <cmath>
#include <jni.h>

namespace
{
std::atomic<int> g_scene{0};
std::atomic<bool> g_bigWindowOpen{false};
std::atomic<float> g_targetX{-1.f};
std::atomic<float> g_targetY{-1.f};
std::atomic<float> g_heroX{-1.f};
std::atomic<float> g_heroY{-1.f};
std::atomic<float> g_playerX{-1.f};
std::atomic<float> g_playerY{-1.f};

// Touch attack (ATK and skill buttons): 0 = off, 1 = monsters, 2 = players (PvP).
std::atomic<int> g_attackHeld{0};
// The Java side renews the held attack every 150 ms; if that stops (button hidden, app paused),
// the attack ends by itself instead of running forever.
std::atomic<int> g_attackHeldFrames{0};
// One cast from a skill button: frames left to try, and on whom.
std::atomic<int> g_attackOnceFrames{0};
std::atomic<int> g_attackOnceMode{1};
constexpr int kHuntingDistance = 8;

// Requests from the touch layer, done on the game thread.
std::atomic<bool> g_toggleSkillList{false};
std::atomic<bool> g_openOptions{false};
// Skill icon of hotkeys 1..5 for the touch buttons: atlas (SkillIconAtlas Atlas enum), column, row.
std::atomic<int> g_slotIcon[5][3];

void UpdateSlotIcons()
{
    if (CharacterAttribute == nullptr || g_pSkillList == nullptr)
        return;
    for (int slot = 1; slot <= 5; ++slot)
    {
        int atlas = 0, column = 0, row = 0;
        const int index = g_pSkillList->GetHotKey(slot);
        if (index >= 0 && index < MAX_MAGIC)
        {
            const auto skill = CharacterAttribute->Skill[index];
            if (skill != 0)
            {
                const UI::Skills::Icon::SkillIcon icon = UI::Skills::Icon::ResolveSkillIcon(
                    {.skillType = skill,
                     .skillUseType = SkillAttribute[skill].SkillUseType,
                     .magicIcon = SkillAttribute[skill].Magic_Icon,
                     .usable = true});
                atlas = static_cast<int>(icon.atlas);
                column = icon.column;
                row = icon.row;
            }
        }
        g_slotIcon[slot - 1][0].store(atlas);
        g_slotIcon[slot - 1][1].store(column);
        g_slotIcon[slot - 1][2].store(row);
    }
}
std::mutex g_commandLock;
std::wstring g_pendingCommand; // a server chat command from the ATALHOS buttons (/banco, /reset...)
std::atomic<bool> g_skillGridOpen{false};
std::atomic<int> g_assignSlot{-1}; // put the current skill on this number (1-5)
int g_setupCountdown = 0;

// New characters start with empty 1-5 and Q W E R. On a phone there is no mouse to drag into them,
// so fill the empty ones: learned skills on 1-5 (in the order the character learned them), and the
// potions in the inventory on Q (healing), W (mana), E (antidote), R (shield/SD). Slots the player
// filled are never changed.
void AutoSetupHotKeys()
{
    if (CharacterAttribute == nullptr || g_pSkillList == nullptr || g_pMainFrame == nullptr)
        return;

    // Skills: hotkey numbers 1..5 are SetHotKey indices 1..5.
    for (int slot = 1; slot <= 5; ++slot)
    {
        if (g_pSkillList->GetHotKey(slot) != -1)
            continue;
        for (int index = 0; index < MAX_MAGIC; ++index)
        {
            if (CharacterAttribute->Skill[index] == AT_SKILL_UNDEFINED)
                continue;
            bool bound = false;
            for (int key = 0; key < 10 && !bound; ++key)
                bound = g_pSkillList->GetHotKey(key) == index;
            if (bound)
                continue;
            g_pSkillList->SetHotKey(slot, index);
            break;
        }
    }

    // Potions.
    if (g_pMyInventory == nullptr || g_pMyInventory->GetInventoryCtrl() == nullptr)
        return;
    auto* inventory = g_pMyInventory->GetInventoryCtrl();
    auto findItem = [inventory](auto matches) -> ITEM* {
        for (size_t i = 0; i < inventory->GetNumberOfItems(); ++i)
        {
            ITEM* item = inventory->GetItem(static_cast<int>(i));
            if (item != nullptr && matches(item->Type))
                return item;
        }
        return nullptr;
    };
    using namespace GameLogic::Items;
    const struct
    {
        int hotKey;
        bool (*matches)(int);
    } potions[] = {
        {mu::ui::window::HOTKEY_Q, [](int t) { return IsHealingPotionType(t); }},
        {mu::ui::window::HOTKEY_W, [](int t) { return IsManaPotionType(t); }},
        {mu::ui::window::HOTKEY_E, [](int t) { return t == ITEM_ANTIDOTE; }},
        {mu::ui::window::HOTKEY_R, [](int t) { return IsShieldPotionType(t); }},
    };
    for (const auto& potion : potions)
    {
        if (g_pMainFrame->GetItemHotKey(potion.hotKey) != -1)
            continue;
        if (ITEM* item = findItem(potion.matches))
            g_pMainFrame->SetItemHotKey(potion.hotKey, item->Type, item->Level);
    }
}

// Windows that fill a side of the screen: the touch buttons step aside while one is open.
bool AnyBigWindowOpen()
{
    using namespace mu::ui::window;
    static const DWORD kWindows[] = {
        INTERFACE_FRIEND,        INTERFACE_MOVEMAP,          INTERFACE_PARTY,          INTERFACE_MYQUEST,
        INTERFACE_NPCQUEST,      INTERFACE_GUILDINFO,        INTERFACE_TRADE,          INTERFACE_STORAGE,
        INTERFACE_STORAGE_EXT,   INTERFACE_MIXINVENTORY,     INTERFACE_COMMAND,        INTERFACE_PET,
        INTERFACE_NPCSHOP,       INTERFACE_INVENTORY,        INTERFACE_INVENTORY_EXT,  INTERFACE_MYSHOP_INVENTORY,
        INTERFACE_PURCHASESHOP_INVENTORY, INTERFACE_CHARACTER, INTERFACE_WINDOW_MENU,  INTERFACE_OPTION,
        INTERFACE_MASTER_LEVEL,  INTERFACE_INGAMESHOP,       INTERFACE_MINI_MAP,       INTERFACE_NPC_DIALOGUE,
        INTERFACE_GENSRANKING,   INTERFACE_MUHELPER,         INTERFACE_MUHELPER_EXT,   INTERFACE_MUHELPER_SKILL_LIST,
        INTERFACE_COMMAND_LIST,  INTERFACE_EMINENCE_ROLETA,  INTERFACE_EMINENCE_EVENTOS,
    };
    for (DWORD key : kWindows)
    {
        if (g_pNewUISystem->IsVisible(key))
            return true;
    }
    return false;
}

bool ToWindow(const vec3_t position, float* x, float* y)
{
    return CameraProjection::WorldToWindowPixel(g_Camera, position, x, y);
}
} // namespace

// Called by the game loop once per frame (Winmain.cpp, Android only).
void AndroidBridgeFrame()
{
    const int scene = static_cast<int>(SceneFlag);
    g_scene.store(scene);

    if (scene != MAIN_SCENE || Hero == nullptr || CharactersClient == nullptr)
    {
        g_bigWindowOpen.store(false);
        g_targetX.store(-1.f);
        g_heroX.store(-1.f);
        g_playerX.store(-1.f);
        return;
    }

    g_bigWindowOpen.store(AnyBigWindowOpen());

    {
        std::wstring command;
        {
            std::lock_guard<std::mutex> lock(g_commandLock);
            command.swap(g_pendingCommand);
        }
        if (!command.empty() && SocketClient != nullptr && Hero != nullptr)
            SocketClient->ToGameServer()->SendPublicChatMessage(MU_C16(Hero->ID), MU_C16(command.c_str()));
    }
    static int iconFrames = 0;
    if (++iconFrames >= 30)
    {
        iconFrames = 0;
        UpdateSlotIcons();
    }
    // OPÇÕES button: the game's own options window (graphics, FPS, interface size), as on the PC.
    if (g_openOptions.exchange(false))
    {
        if (g_pNewUISystem->IsVisible(mu::ui::window::INTERFACE_OPTION))
            g_pNewUISystem->Hide(mu::ui::window::INTERFACE_OPTION);
        else
            g_pNewUISystem->Show(mu::ui::window::INTERFACE_OPTION);
    }
    if (g_toggleSkillList.exchange(false) && g_pSkillList != nullptr)
        g_pSkillList->OnCurrentSkillClick();
    const int assign = g_assignSlot.exchange(-1);
    if (assign >= 1 && assign <= 9 && g_pSkillList != nullptr)
    {
        g_pSkillList->SetHotKey(assign, Hero->CurrentSkill);
        if (g_pSkillList->IsSkillGridOpen())
            g_pSkillList->OnCurrentSkillClick(); // close the list: done
    }
    g_skillGridOpen.store(g_pSkillList != nullptr && g_pSkillList->IsSkillGridOpen());
    if (--g_setupCountdown <= 0)
    {
        g_setupCountdown = 60; // about once a second
        AutoSetupHotKeys();
    }

    const OBJECT& hero = Hero->Object;
    vec3_t heroPos;
    Vector(hero.Position[0], hero.Position[1], hero.Position[2] + 80.f, heroPos);
    float hx = -1.f;
    float hy = -1.f;
    if (ToWindow(heroPos, &hx, &hy))
    {
        g_heroX.store(hx);
        g_heroY.store(hy);
    }

    // Nearest living monster and nearest other player (about 9 tiles at most): where the skill
    // buttons aim, in normal mode and in PvP mode.
    float bestMonster = 900.f * 900.f;
    float bestPlayer = 900.f * 900.f;
    float tx = -1.f;
    float ty = -1.f;
    float px = -1.f;
    float py = -1.f;
    int monsterKey = -1;
    int playerKey = -1;
    for (int i = 0; i < MAX_CHARACTERS_CLIENT; ++i)
    {
        CHARACTER* c = &CharactersClient[i];
        const OBJECT* o = &c->Object;
        if (c == Hero || !o->Live || !o->Visible || c->Dead > 0)
            continue;
        const bool monster = o->Kind == KIND_MONSTER && IsMonster(c);
        const bool player = o->Kind == KIND_PLAYER;
        if (!monster && !player)
            continue;

        const float dx = o->Position[0] - hero.Position[0];
        const float dy = o->Position[1] - hero.Position[1];
        const float d2 = dx * dx + dy * dy;
        if (d2 >= (monster ? bestMonster : bestPlayer))
            continue;

        vec3_t aim;
        Vector(o->Position[0], o->Position[1], o->Position[2] + o->BoundingBoxMax[2] * 0.5f, aim);
        float sx = -1.f;
        float sy = -1.f;
        ToWindow(aim, &sx, &sy); // off screen still counts as a target

        if (monster)
        {
            bestMonster = d2;
            tx = sx;
            ty = sy;
            monsterKey = c->Key;
        }
        else
        {
            bestPlayer = d2;
            px = sx;
            py = sy;
            playerKey = c->Key;
        }
    }
    g_targetX.store(tx);
    g_targetY.store(ty);
    g_playerX.store(px);
    g_playerY.store(py);

    // ATK held or a skill button tapped: attack the nearest target without the mouse, the same
    // way the MU Helper does (walks into range when needed, casts the selected skill).
    int mode = g_attackHeld.load();
    if (mode != 0)
    {
        const int left = g_attackHeldFrames.load();
        if (left <= 0)
        {
            g_attackHeld.store(0);
            mode = 0;
        }
        else
        {
            g_attackHeldFrames.store(left - 1);
        }
    }
    const int onceFrames = g_attackOnceFrames.load();
    const bool once = mode == 0 && onceFrames > 0;
    if (once)
    {
        mode = g_attackOnceMode.load();
        g_attackOnceFrames.store(onceFrames - 1);
    }
    if (mode == 0)
        return;
    // With the MU Helper on, the helper is the one attacking (as on the PC). Casting from here at the
    // same time made both cancel each other and the hero stood still (seen with the Dark Lord).
    if (MUHelper::g_MuHelper.IsActive())
        return;

    const bool pvp = mode == 2;
    const int targetKey = pvp ? playerKey : monsterKey;
    const ActionSkillType skill = CharacterAttribute != nullptr
                                      ? static_cast<ActionSkillType>(CharacterAttribute->Skill[Hero->CurrentSkill])
                                      : AT_SKILL_UNDEFINED;
    // Same order as the MU Helper: one action at a time, the skill only when it can be used now
    // (mana, cooldown, range), otherwise the normal attack.
    if (GameLogic::Automation::IsSwingInProgress())
        return;

    bool done = false;
    bool castTried = false;
    if (skill > AT_SKILL_UNDEFINED)
    {
        using GameLogic::Automation::SkillResult;
        const float distance = gSkillManager.GetSkillDistance(skill, Hero);
        // Like the PC: a skill never walks after a monster. A target inside the skill's reach is aimed
        // at; otherwise the skill goes off right where the hero stands (Twisting Slash, Evil Spirit,
        // Inferno...), so holding ATK keeps casting it.
        bool aimed = false;
        if (targetKey >= 0)
        {
            for (int i = 0; i < MAX_CHARACTERS_CLIENT; ++i)
            {
                const CHARACTER* c = &CharactersClient[i];
                if (c->Key != targetKey || !c->Object.Live)
                    continue;
                const float dx = (c->Object.Position[0] - Hero->Object.Position[0]) / TERRAIN_SCALE;
                const float dy = (c->Object.Position[1] - Hero->Object.Position[1]) / TERRAIN_SCALE;
                aimed = std::sqrt(dx * dx + dy * dy) <= distance - 1.0f; // safely inside: no step needed
                break;
            }
        }
        castTried = true;
        SkillResult result = GameLogic::Automation::CastSkill(skill, aimed, aimed ? targetKey : -1, pvp, 0);
        if (aimed && (result == SkillResult::Blocked || result == SkillResult::NoPath || result == SkillResult::NotInView
                      || result == SkillResult::NotAttackable || result == SkillResult::Approaching))
            result = GameLogic::Automation::CastSkill(skill, false, -1, pvp, 0);
        done = result == SkillResult::Cast;
        if (result == SkillResult::Refused)
            castTried = false; // no mana / not usable now: the normal attack instead
    }
    if (!castTried && targetKey >= 0 && !Hero->Movement)
    {
        // with a skill selected the normal attack only hits what is next to the hero (no walking)
        const auto basic = GameLogic::Automation::AttackObject(targetKey, pvp, skill > AT_SKILL_UNDEFINED ? 1 : kHuntingDistance);
        done = basic == GameLogic::Automation::AttackResult::Attacked;
    }
    if (once && done)
        g_attackOnceFrames.store(0);
}

extern "C" {

JNIEXPORT jint JNICALL Java_com_eminence_mumobile_GameActivity_nativeScene(JNIEnv*, jclass)
{
    return g_scene.load();
}

// Whether the MU Helper is really running (the HELPER button shows this, not its own guess).
JNIEXPORT jboolean JNICALL Java_com_eminence_mumobile_GameActivity_nativeHelperActive(JNIEnv*, jclass)
{
    return MUHelper::g_MuHelper.IsActive() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_com_eminence_mumobile_GameActivity_nativeBigWindowOpen(JNIEnv*, jclass)
{
    return g_bigWindowOpen.load() ? JNI_TRUE : JNI_FALSE;
}

// {monsterX, monsterY, heroX, heroY, playerX, playerY} in window pixels; -1 when there is none.
JNIEXPORT jfloatArray JNICALL Java_com_eminence_mumobile_GameActivity_nativeAim(JNIEnv* env, jclass)
{
    const jfloat values[6] = {g_targetX.load(), g_targetY.load(), g_heroX.load(),
                              g_heroY.load(),   g_playerX.load(), g_playerY.load()};
    jfloatArray result = env->NewFloatArray(6);
    if (result != nullptr)
        env->SetFloatArrayRegion(result, 0, 6, values);
    return result;
}

// ATK button: mode 0 = released, 1 = attack monsters, 2 = attack players.
JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeSetAttack(JNIEnv*, jclass, jint mode)
{
    g_attackHeld.store(mode);
    g_attackHeldFrames.store(mode != 0 ? 30 : 0); // about half a second until the next renewal
}

// Skill button tap: cast the selected skill once (trying for up to about a second).
JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeAttackOnce(JNIEnv*, jclass, jint mode)
{
    g_attackOnceMode.store(mode);
    g_attackOnceFrames.store(45);
}

// Whether the skill list (grid) is open: then a tap on 1-5 puts the selected skill there.
JNIEXPORT jboolean JNICALL Java_com_eminence_mumobile_GameActivity_nativeSkillGridOpen(JNIEnv*, jclass)
{
    return g_skillGridOpen.load() ? JNI_TRUE : JNI_FALSE;
}

// SKILLS button: open or close the skill list (the click on the current-skill icon on the PC).
JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeToggleSkillList(JNIEnv*, jclass)
{
    g_toggleSkillList.store(true);
}

// Icons of skill buttons 1..5: 15 ints, (atlas, column, row) per slot; atlas 0 = empty.
JNIEXPORT jintArray JNICALL Java_com_eminence_mumobile_GameActivity_nativeSlotIcons(JNIEnv* env, jclass)
{
    jint values[15];
    for (int i = 0; i < 5; ++i)
        for (int k = 0; k < 3; ++k)
            values[i * 3 + k] = g_slotIcon[i][k].load();
    jintArray out = env->NewIntArray(15);
    env->SetIntArrayRegion(out, 0, 15, values);
    return out;
}

JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeOpenOptions(JNIEnv*, jclass)
{
    g_openOptions.store(true);
}

// ATALHOS buttons: send a server command as if typed in the chat (only plain ASCII commands).
JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeChatCommand(JNIEnv* env, jclass, jstring text)
{
    if (text == nullptr)
        return;
    const char* utf = env->GetStringUTFChars(text, nullptr);
    std::wstring command;
    for (const char* c = utf; *c != 0 && command.size() < 60; ++c)
        command.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*c)));
    env->ReleaseStringUTFChars(text, utf);
    std::lock_guard<std::mutex> lock(g_commandLock);
    g_pendingCommand = command;
}

// Long press on 1-5: put the skill that is selected now on that number.
JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeAssignSkill(JNIEnv*, jclass, jint slot)
{
    g_assignSlot.store(slot);
}

} // extern "C"
