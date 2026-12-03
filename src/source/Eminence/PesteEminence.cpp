#include "stdafx.h"
#include "Eminence/PesteEminence.h"

#include "Data/GameData/ItemData/ItemModelSlots.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Render/Effects/ZzzEffect.h"
#include "Render/Textures/ZzzOpenglUtil.h"
#include "Engine/Object/ZzzObject.h"
#include "Core/Utilities/Random.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Eminence::Peste
{
bool IsPesteModel(int modelType)
{
    if (!Data::Items::IsItemModelSlot(modelType))
    {
        return false;
    }

    const int type = Data::Items::ToItemType(modelType);
    const int group = type / MAX_ITEM_INDEX;
    const int number = type % MAX_ITEM_INDEX;
    if (group >= 7 && group <= 11)
    {
        return number == 116 || number == 117; // set
    }

    return (group == 0 && number == 109) ||  // espada
           (group == 2 && number == 107) ||  // maca
           (group == 5 && number == 109) ||  // cetro / staff
           (group == 6 && number == 108) ||  // escudo
           (group == 12 && number == 208);   // asa
}

bool IsCustomModel(int modelType)
{
    if (!Data::Items::IsItemModelSlot(modelType))
    {
        return false;
    }

    const int type = Data::Items::ToItemType(modelType);
    const int group = type / MAX_ITEM_INDEX;
    const int number = type % MAX_ITEM_INDEX;
    if (group <= 11)
    {
        return number >= 100;
    }
    return group <= 14 && number >= 200;
}

int CountPieces(const CHARACTER* c)
{
    if (c == nullptr)
    {
        return 0;
    }

    int count = 0;
    for (int k = 1; k <= 5; ++k)
    {
        if (IsPesteModel(c->BodyPart[k].Type))
        {
            ++count;
        }
    }
    return count;
}

namespace
{
void Puff(const OBJECT* o, float dx, float dy, float z, float spread, const vec3_t light, float scale, int subType = 77)
{
    vec3_t position;
    VectorCopy(o->Position, position);
    position[0] += dx + static_cast<float>(Random::Rand() % static_cast<int>(spread * 2 + 1)) - spread;
    position[1] += dy + static_cast<float>(Random::Rand() % static_cast<int>(spread * 2 + 1)) - spread;
    position[2] += z;
    vec3_t angle;
    VectorCopy(o->Angle, angle);
    vec3_t color;
    VectorCopy(light, color);
    CreateParticle(BITMAP_SMOKE + 1, position, angle, color, subType, scale);
}
} // namespace

namespace
{
// Rastro de fumaca de cada set (numero da armadura, grupo 8). Cores claras (soma > 1.2) sao fumaca branca
// aditiva; escuras sao fumaca opaca.
struct Rastro
{
    short numero;
    float r, g, b;
};

constexpr float kBranco = 0.50f;
const Rastro kRastros[] = {
    {100, 0.55f, 0.52f, 0.45f}, {101, 0.55f, 0.52f, 0.45f},  // Celestial: branco quente
    {102, 0.22f, 0.22f, 0.24f}, {103, 0.22f, 0.22f, 0.24f},  // Death Shadow: cinza escuro
    {104, 0.40f, 0.46f, 0.55f}, {105, 0.40f, 0.46f, 0.55f},  // Titanium Blue: cinza azulado
    {106, 0.26f, 0.22f, 0.30f}, {107, 0.26f, 0.22f, 0.30f},  // Necromancer: cinza roxo
    {108, 0.24f, 0.24f, 0.25f}, {109, 0.24f, 0.24f, 0.25f},  // Fable Black: cinza escuro
    {110, kBranco, kBranco, kBranco + 0.02f},                // White: branco
    {111, 0.30f, 0.20f, 0.20f},                              // Itachi: cinza avermelhado
    {112, 0.28f, 0.24f, 0.32f},                              // Sasuke: cinza roxo
    {113, 0.26f, 0.26f, 0.26f},                              // Goku Black: cinza
    {114, 0.52f, 0.42f, 0.46f},                              // Goku Black Rose: rosado claro
    {115, 0.30f, 0.18f, 0.18f},                              // Black Hell: vermelho escuro
    {118, kBranco, kBranco, kBranco + 0.03f}, {119, kBranco, kBranco, kBranco + 0.03f}, // Archangel
    {120, 0.30f, 0.24f, 0.20f}, {121, 0.30f, 0.24f, 0.20f},  // Black Pumpkin
    {122, 0.26f, 0.26f, 0.27f}, {123, 0.26f, 0.26f, 0.27f},  // Ninja
    {124, 0.44f, 0.44f, 0.44f},                              // Cumber: cinza claro
    {125, kBranco, kBranco, kBranco + 0.04f},                // Shibai: branco
    {126, 0.46f, 0.46f, 0.44f},                              // Ares
    {127, 0.30f, 0.20f, 0.20f},                              // Madara
    {128, 0.26f, 0.25f, 0.22f},                              // Gold Black
    {129, 0.52f, 0.52f, 0.54f}, {130, 0.52f, 0.52f, 0.54f},  // Legacy
    {131, 0.30f, 0.30f, 0.31f}, {132, 0.30f, 0.30f, 0.31f},  // Smoke: cinza denso
    {240, 0.28f, 0.28f, 0.29f},                              // Skull
    {241, 0.52f, 0.46f, 0.50f}, {242, 0.50f, 0.50f, 0.52f},  // Knight Love
    {243, 0.42f, 0.48f, 0.55f}, {244, 0.42f, 0.48f, 0.55f}, {245, 0.42f, 0.48f, 0.55f}, // Poseidon
    {246, 0.42f, 0.48f, 0.55f}, {247, 0.42f, 0.48f, 0.55f}, {248, 0.42f, 0.48f, 0.55f},
    {249, 0.42f, 0.48f, 0.55f},
    {250, 0.52f, 0.54f, 0.58f},                              // Diamond
    {251, kBranco, kBranco, kBranco},                        // Supreme
    {252, 0.30f, 0.20f, 0.21f}, {253, 0.30f, 0.20f, 0.21f},  // Vamp
    {254, 0.50f, 0.50f, 0.54f}, {255, 0.50f, 0.50f, 0.54f},  // Kronus 2.0
    {256, 0.22f, 0.22f, 0.24f},                              // Black Xmas
    {257, 0.25f, 0.22f, 0.23f}, {258, 0.25f, 0.22f, 0.23f},  // Christmas Black
    {259, 0.26f, 0.32f, 0.26f}, {260, 0.26f, 0.32f, 0.26f}, {261, 0.26f, 0.32f, 0.26f}, // Poison Christmas
    {262, 0.26f, 0.32f, 0.26f}, {263, 0.26f, 0.32f, 0.26f}, {264, 0.26f, 0.32f, 0.26f},
    {265, 0.50f, 0.48f, 0.46f}, {266, 0.50f, 0.48f, 0.46f}, {267, 0.50f, 0.48f, 0.46f}, // Ancestral Christmas
    {268, 0.50f, 0.48f, 0.46f}, {269, 0.50f, 0.48f, 0.46f}, {270, 0.50f, 0.48f, 0.46f},
    {271, 0.20f, 0.36f, 0.24f},                              // Cobra V2: verde escuro
    {272, 0.50f, 0.42f, 0.18f},                              // Gold Black: dourado escuro
};

int NumeroDoGrupo(int modelType, int grupo)
{
    if (!Data::Items::IsItemModelSlot(modelType))
    {
        return -1;
    }
    const int type = Data::Items::ToItemType(modelType);
    return type / MAX_ITEM_INDEX == grupo ? type % MAX_ITEM_INDEX : -1;
}

bool ModoLeve()
{
    static const bool leve = []
    {
#ifdef _WIN32
        wchar_t v[8] = {};
        return GetEnvironmentVariableW(L"EMINENCE_LEVE", v, 8) > 0;
#else
        return std::getenv("EMINENCE_LEVE") != nullptr;
#endif
    }();
    return leve;
}

// o personagem andou desde o ultimo quadro?
bool Andando(const OBJECT* o)
{
    struct Ultima
    {
        const OBJECT* o;
        float x, y;
    };
    static Ultima ultimas[64] = {};
    Ultima* slot = &ultimas[(reinterpret_cast<uintptr_t>(o) >> 4) % 64];
    const bool andou = slot->o == o && (std::fabs(slot->x - o->Position[0]) + std::fabs(slot->y - o->Position[1])) > 1.5f;
    slot->o = o;
    slot->x = o->Position[0];
    slot->y = o->Position[1];
    return andou;
}

void EfeitosExtras(const OBJECT* o, int armadura, int pecas, bool andando);

void SpawnRastros(const CHARACTER* c, const OBJECT* o)
{
    if (ModoLeve())
    {
        return;
    }

    const int armadura = NumeroDoGrupo(c->BodyPart[BODYPART_ARMOR].Type, 8);
    const Rastro* rastro = nullptr;
    if (armadura >= 100 && armadura != 116 && armadura != 117) // Peste tem a fumaca preta dela
    {
        for (const Rastro& r : kRastros)
        {
            if (r.numero == armadura)
            {
                rastro = &r;
                break;
            }
        }
    }

    const bool andando = Andando(o);
    vec3_t cor;
    if (rastro != nullptr)
    {
        int pecas = 0;
        for (int k = 1; k <= 5; ++k)
        {
            if (NumeroDoGrupo(c->BodyPart[k].Type, 6 + k) == armadura)
            {
                ++pecas;
            }
        }
        // sombra no estilo da Peste: cor do set bem escurecida (escuro = fumaca mais forte na tela)
        Vector(rastro->r * 0.45f, rastro->g * 0.45f, rastro->b * 0.45f, cor);
        if (rand_fps_check(std::max(1, (andando ? 6 : 8) - pecas)))
        {
            Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 120 + 20), 32.f, cor, 2.0f, 76);
            Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 100 + 40), 24.f, cor, 1.6f, 76);
        }
        if (pecas >= 5 && rand_fps_check(andando ? 3 : 6))
        {
            Puff(o, 0.f, 0.f, 5.f, 28.f, cor, 2.6f, 76); // nevoa aos pes com o set completo
        }
        EfeitosExtras(o, armadura, pecas, andando);
    }

    // armas, escudos e asas novas: fumaca cinza clara leve
    Vector(0.44f, 0.44f, 0.46f, cor);
    const bool armaNova = (IsCustomModel(c->Weapon[0].Type) && !IsPesteModel(c->Weapon[0].Type)) ||
                          (IsCustomModel(c->Weapon[1].Type) && !IsPesteModel(c->Weapon[1].Type));
    if (armaNova && rand_fps_check(andando ? 4 : 8))
    {
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 40 + 80), 45.f, cor, 0.8f, 76);
    }
    if (IsCustomModel(c->Wing.Type) && !IsPesteModel(c->Wing.Type) && rand_fps_check(andando ? 3 : 7))
    {
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 70 + 110), 70.f, cor, 1.4f, 76);
    }
}

// ponto aleatorio em volta do corpo
void PontoNoCorpo(const OBJECT* o, float zMin, float zMax, float spread, vec3_t out)
{
    VectorCopy(o->Position, out);
    const int s = static_cast<int>(spread * 2 + 1);
    out[0] += static_cast<float>(Random::Rand() % s) - spread;
    out[1] += static_cast<float>(Random::Rand() % s) - spread;
    out[2] += zMin + static_cast<float>(Random::Rand() % std::max(1, static_cast<int>(zMax - zMin)));
}

// efeitos extras por set (alem da fumaca): raios, bolhas, neve, fogo, faiscas
void EfeitosExtras(const OBJECT* o, int armadura, int pecas, bool andando)
{
    if (pecas < 3)
    {
        return; // so com 3 ou mais pecas do mesmo set
    }

    vec3_t a, b, luz;
    vec3_t angle;
    VectorCopy(o->Angle, angle);
    const int ritmo = std::max(1, 7 - pecas); // set completo = mais efeito

    if (armadura >= 265 && armadura <= 270)
    {
        // Ancestral: raios azuis estalando em volta da armadura
        if (rand_fps_check(ritmo + 2))
        {
            PontoNoCorpo(o, 60.f, 180.f, 45.f, a);
            PontoNoCorpo(o, 60.f, 180.f, 45.f, b);
            CreateJoint(BITMAP_JOINT_THUNDER, a, b, angle, 14, const_cast<OBJECT*>(o), 25.f);
        }
    }
    else if (armadura >= 259 && armadura <= 264)
    {
        // Poison: bolhas verdes subindo
        if (rand_fps_check(ritmo))
        {
            Vector(0.35f, 1.f, 0.35f, luz);
            PontoNoCorpo(o, 20.f, 150.f, 35.f, a);
            CreateParticle(BITMAP_BUBBLE, a, angle, luz, 1);
        }
    }
    else if (armadura >= 256 && armadura <= 258)
    {
        // Black Xmas / Christmas Black: flocos de neve caindo em volta
        if (rand_fps_check(ritmo))
        {
            Vector(1.f, 1.f, 1.f, luz);
            PontoNoCorpo(o, 180.f, 260.f, 70.f, a);
            CreateParticle(BITMAP_SNOW_EFFECT_1, a, angle, luz, 0, 0.5f);
        }
    }
    else if (armadura >= 129 && armadura <= 132)
    {
        // Legacy / Smoke: fogo saindo das costas e dos ombros
        if (rand_fps_check(andando ? ritmo : ritmo + 1))
        {
            Vector(1.f, 1.f, 1.f, luz);
            PontoNoCorpo(o, 110.f, 170.f, 22.f, a);
            CreateParticle(BITMAP_FIRE, a, angle, luz, Random::RangeInt(0, 3));
        }
        if (rand_fps_check(ritmo * 4))
        {
            Vector(1.f, 0.6f, 0.3f, luz);
            PontoNoCorpo(o, 110.f, 170.f, 22.f, a);
            CreateParticle(BITMAP_SPARK, a, angle, luz);
        }
    }
    else if (armadura == 100 || armadura == 101)
    {
        // Celestial: faiscas douradas subindo
        if (rand_fps_check(ritmo))
        {
            Vector(1.f, 0.8f, 0.35f, luz);
            PontoNoCorpo(o, 30.f, 170.f, 35.f, a);
            CreateParticle(BITMAP_SPARK, a, angle, luz);
        }
    }
}
} // namespace

void SpawnSmoke(const CHARACTER* c, const OBJECT* o)
{
    if (c == nullptr || o == nullptr || !o->Live)
    {
        return;
    }

    SpawnRastros(c, o);

    const bool armor = IsPesteModel(c->BodyPart[BODYPART_ARMOR].Type);
    const bool wing = IsPesteModel(c->Wing.Type);
    const bool weapon0 = IsPesteModel(c->Weapon[0].Type);
    const bool weapon1 = IsPesteModel(c->Weapon[1].Type);
    if (!armor && !wing && !weapon0 && !weapon1)
    {
        return;
    }

    vec3_t smoke;
    Vector(0.17f, 0.15f, 0.19f, smoke);
    vec3_t mist;
    Vector(0.2f, 0.1f, 0.26f, mist);

    // Corpo: com o set completo, uma nuvem a cada ~2 quadros; menos pecas, mais rala.
    if (armor && rand_fps_check(std::max(1, 7 - CountPieces(c))))
    {
        // Duas nuvens sobrepostas: mais densa, nao parece sombra.
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 120 + 20), 35.f, smoke, 2.0f);
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 100 + 40), 25.f, smoke, 1.6f);
        if (Random::Rand() % 2 == 0)
        {
            Puff(o, 0.f, 0.f, 5.f, 30.f, mist, 2.8f); // nevoa aos pes
        }
    }

    // Rastro: fumaca que sobe do corpo e passa acima da cabeca.
    if (armor && rand_fps_check(std::max(2, 8 - CountPieces(c))))
    {
        vec3_t trail;
        Vector(0.15f, 0.13f, 0.17f, trail);
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 40 + 130), 20.f, trail, 1.8f, 78);
    }

    // Asa: fumaca saindo das costas, mais alta e aberta.
    if (wing && rand_fps_check(3))
    {
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 80 + 120), 80.f, smoke, 2.4f);
    }

    // Armas e escudo: fios de fumaca na altura das maos.
    if ((weapon0 || weapon1) && rand_fps_check(4))
    {
        Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 50 + 80), 55.f, smoke, 1.5f);
    }
}
} // namespace Eminence::Peste

namespace Eminence::Ajustes
{
namespace
{
struct Tabela
{
    Montaria montarias[8];
    Pet pets[9];
    Tabela()
    {
        // padroes (os cavalos sao mais altos que o Fenrir)
        montarias[6] = {-45.f, -25.f, 0.78f, 0.0004f};
        montarias[7] = {0.f, -15.f, 0.70f, 0.0004f};
        FILE* f = _wfopen(L"Data\\Eminence\\eminence-ajustes.txt", L"r");
        if (f == nullptr)
        {
            return;
        }
        char linha[256];
        while (fgets(linha, sizeof(linha), f) != nullptr)
        {
            int n = 0;
            float a = 0, b = 0, c = 0, d = 0;
            int p = 0, q = 0;
            if (sscanf(linha, "montaria %d %f %f %f %f", &n, &a, &b, &c, &d) == 5 && n >= 1 && n <= 7)
            {
                montarias[n] = {a, b, c, d};
            }
            else if (sscanf(linha, "pet %d %d %d %f %f", &n, &p, &q, &c, &d) == 5 && n >= 200 && n <= 208)
            {
                pets[n - 200] = {p, q, c, d};
            }
        }
        fclose(f);
    }
};

const Tabela& Get()
{
    static const Tabela t;
    return t;
}
} // namespace

const Montaria& GetMontaria(int numero)
{
    return Get().montarias[numero >= 1 && numero <= 7 ? numero : 0];
}

const Pet& GetPet(int numero)
{
    return Get().pets[numero >= 200 && numero <= 208 ? numero - 200 : 0];
}
} // namespace Eminence::Ajustes
