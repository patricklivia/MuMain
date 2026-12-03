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

    // Nearest living monster (about 9 tiles at most): where the skill buttons aim.
    float best = 900.f * 900.f;
    float tx = -1.f;
    float ty = -1.f;
    for (int i = 0; i < MAX_CHARACTERS_CLIENT; ++i)
    {
        CHARACTER* c = &CharactersClient[i];
        const OBJECT* o = &c->Object;
        if (!o->Live || !o->Visible || c->Dead > 0 || o->Kind != KIND_MONSTER)
            continue;

        const float dx = o->Position[0] - hero.Position[0];
        const float dy = o->Position[1] - hero.Position[1];
        const float d2 = dx * dx + dy * dy;
        if (d2 >= best)
            continue;

        vec3_t aim;
        Vector(o->Position[0], o->Position[1], o->Position[2] + o->BoundingBoxMax[2] * 0.5f, aim);
        float sx = 0.f;
        float sy = 0.f;
        if (!ToWindow(aim, &sx, &sy))
            continue;

        best = d2;
        tx = sx;
        ty = sy;
    }
    g_targetX.store(tx);
    g_targetY.store(ty);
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

// {targetX, targetY, heroX, heroY} in window pixels; -1 when there is none.
JNIEXPORT jfloatArray JNICALL Java_com_eminence_mumobile_GameActivity_nativeAim(JNIEnv* env, jclass)
{
    const jfloat values[4] = {g_targetX.load(), g_targetY.load(), g_heroX.load(), g_heroY.load()};
    jfloatArray result = env->NewFloatArray(4);
    if (result != nullptr)
        env->SetFloatArrayRegion(result, 0, 4, values);
    return result;
}

} // extern "C"
