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
// One cast from a skill button: frames left to try, and on whom.
std::atomic<int> g_attackOnceFrames{0};
std::atomic<int> g_attackOnceMode{1};
constexpr int kHuntingDistance = 8;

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
        const bool monster = o->Kind == KIND_MONSTER;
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
    const int onceFrames = g_attackOnceFrames.load();
    const bool once = mode == 0 && onceFrames > 0;
    if (once)
    {
        mode = g_attackOnceMode.load();
        g_attackOnceFrames.store(onceFrames - 1);
    }
    if (mode == 0)
        return;

    const bool pvp = mode == 2;
    const int targetKey = pvp ? playerKey : monsterKey;
    const ActionSkillType skill = CharacterAttribute != nullptr
                                      ? static_cast<ActionSkillType>(CharacterAttribute->Skill[Hero->CurrentSkill])
                                      : AT_SKILL_UNDEFINED;
    bool done = false;
    if (skill > AT_SKILL_UNDEFINED)
    {
        using GameLogic::Automation::SkillResult;
        const SkillResult result =
            GameLogic::Automation::CastSkill(skill, targetKey >= 0, targetKey, pvp, kHuntingDistance);
        done = result == SkillResult::Cast;
        if ((result == SkillResult::Refused || result == SkillResult::NotAttackable) && targetKey >= 0)
        {
            const auto basic = GameLogic::Automation::AttackObject(targetKey, pvp, kHuntingDistance);
            done = basic == GameLogic::Automation::AttackResult::Attacked;
        }
    }
    else if (targetKey >= 0)
    {
        const auto basic = GameLogic::Automation::AttackObject(targetKey, pvp, kHuntingDistance);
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
}

// Skill button tap: cast the selected skill once (trying for up to about a second).
JNIEXPORT void JNICALL Java_com_eminence_mumobile_GameActivity_nativeAttackOnce(JNIEnv*, jclass, jint mode)
{
    g_attackOnceMode.store(mode);
    g_attackOnceFrames.store(45);
}

} // extern "C"
