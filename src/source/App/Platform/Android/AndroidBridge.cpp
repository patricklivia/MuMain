// MU Eminence Mobile: what the Android touch layer (GameActivity.java) needs to know about the game.
//
// The game thread refreshes a small snapshot once per frame (AndroidBridgeFrame); the Java UI thread
// reads it through the JNI functions below. Only plain atomics cross threads.

#include "stdafx.h"

#include "Camera/CameraProjection.h"
#include "Camera/CameraState.h"
#include "Engine/Object/ZzzCharacter.h"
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
        float sx = 0.f;
        float sy = 0.f;
        if (!ToWindow(aim, &sx, &sy))
            continue;

        if (monster)
        {
            bestMonster = d2;
            tx = sx;
            ty = sy;
        }
        else
        {
            bestPlayer = d2;
            px = sx;
            py = sy;
        }
    }
    g_targetX.store(tx);
    g_targetY.store(ty);
    g_playerX.store(px);
    g_playerY.store(py);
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

} // extern "C"
