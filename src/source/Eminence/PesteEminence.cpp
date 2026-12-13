#include "stdafx.h"
#include "Eminence/PesteEminence.h"
#include "Eminence/Titulos.h"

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
#include <windows.h>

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
    // Cavaleiros do Zodiaco (294-306 ouro, 307-319 negro): elmo, armadura, calca, luvas e botas com o mesmo numero
    {294, 0.55f, 0.47f, 0.25f}, {295, 0.55f, 0.47f, 0.25f}, {296, 0.55f, 0.47f, 0.25f}, {297, 0.55f, 0.47f, 0.25f},
    {298, 0.55f, 0.47f, 0.25f}, {299, 0.55f, 0.47f, 0.25f}, {300, 0.55f, 0.47f, 0.25f}, {301, 0.55f, 0.47f, 0.25f},
    {302, 0.55f, 0.47f, 0.25f}, {303, 0.55f, 0.47f, 0.25f}, {304, 0.55f, 0.47f, 0.25f}, {305, 0.55f, 0.47f, 0.25f},
    {306, 0.55f, 0.47f, 0.25f},
    {307, 0.14f, 0.11f, 0.11f}, {308, 0.14f, 0.11f, 0.11f}, {309, 0.14f, 0.11f, 0.11f}, {310, 0.14f, 0.11f, 0.11f},
    {311, 0.14f, 0.11f, 0.11f}, {312, 0.14f, 0.11f, 0.11f}, {313, 0.14f, 0.11f, 0.11f}, {314, 0.14f, 0.11f, 0.11f},
    {315, 0.14f, 0.11f, 0.11f}, {316, 0.14f, 0.11f, 0.11f}, {317, 0.14f, 0.11f, 0.11f}, {318, 0.14f, 0.11f, 0.11f},
    {319, 0.14f, 0.11f, 0.11f},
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
        wchar_t v[8] = {};
        return GetEnvironmentVariableW(L"EMINENCE_LEVE", v, 8) > 0;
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
void ZodiacoNegro(const OBJECT* o, int pecas, bool andando);
void ZodiacoOuro(const OBJECT* o, int pecas, bool andando);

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

    // Zodiaco: qualquer peca (elmo, armadura, calca, luvas, botas) liga o efeito; mais forte a cada peca.
    {
        int negro = 0;
        int ouro = 0;
        for (int k = 1; k <= 5; ++k)
        {
            const int n = NumeroDoGrupo(c->BodyPart[k].Type, 6 + k);
            if (n >= 307 && n <= 319)
                ++negro;
            else if (n >= 294 && n <= 306)
                ++ouro;
        }
        if (negro > 0)
            ZodiacoNegro(o, negro, andando);
        else if (ouro > 0)
            ZodiacoOuro(o, ouro, andando);
    }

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

// efeitos extras por set (alem da fumaca): raios, veneno, neve, fogo, brilho dourado
// (versao final aprovada no PC, pacotes 105 a 107)
void ZodiacoNegro(const OBJECT* o, int pecas, bool andando);
void ZodiacoOuro(const OBJECT* o, int pecas, bool andando);

void EfeitosExtras(const OBJECT* o, int armadura, int pecas, bool andando)
{
    if (armadura >= 294 && armadura <= 319)
    {
        return; // Zodiaco: efeitos proprios em SpawnRastros (contam qualquer peca do Zodiaco, nao so a armadura)
    }
    if (pecas < 3)
    {
        return; // so com 3 ou mais pecas do mesmo set
    }

    vec3_t a, b, luz, peito;
    vec3_t angle;
    VectorCopy(o->Angle, angle);
    VectorCopy(o->Position, peito);
    peito[2] += 120.f;
    const bool completo = pecas >= 5;
    auto* dono = const_cast<OBJECT*>(o);

    if (armadura >= 265 && armadura <= 270)
    {
        // Ancestral: aura azul + relampagos de verdade (raio em zigue-zague, igual a skill Lightning)
        Vector(0.35f, 0.5f, 1.f, luz);
        CreateSprite(BITMAP_FLARE_BLUE, peito, 1.6f, luz, dono);
        if (rand_fps_check(completo ? 14 : 22))
        {
            // relampago caindo do ceu no personagem
            VectorCopy(o->Position, a);
            a[0] += static_cast<float>(Random::Rand() % 160 - 80);
            a[1] += static_cast<float>(Random::Rand() % 160 - 80);
            a[2] += 450.f;
            CreateJoint(BITMAP_JOINT_THUNDER, a, peito, angle, 0, nullptr, 50.f);
            CreateJoint(BITMAP_JOINT_THUNDER, a, peito, angle, 0, nullptr, 10.f);
            Vector(0.5f, 0.6f, 1.f, b);
            CreateParticle(BITMAP_SHINY, peito, angle, b, 4, 1.2f);
        }
        if (rand_fps_check(completo ? 6 : 9))
        {
            // arco eletrico saindo do corpo para o lado
            PontoNoCorpo(o, 60.f, 170.f, 20.f, a);
            VectorCopy(a, b);
            const float ang = static_cast<float>(Random::Rand() % 360) * 3.14159f / 180.f;
            b[0] += std::cos(ang) * 130.f;
            b[1] += std::sin(ang) * 130.f;
            b[2] += static_cast<float>(Random::Rand() % 80 - 60);
            CreateJoint(BITMAP_JOINT_THUNDER, a, b, angle, 0, nullptr, 30.f);
            CreateJoint(BITMAP_JOINT_THUNDER, a, b, angle, 0, nullptr, 8.f);
        }
    }
    else if (armadura >= 259 && armadura <= 264)
    {
        // Poison: nevoa toxica verde brilhante + bolhas verdes
        Vector(0.15f, 0.9f, 0.2f, luz);
        if (rand_fps_check(completo ? 3 : 5))
        {
            PontoNoCorpo(o, 30.f, 160.f, 40.f, a);
            CreateParticle(BITMAP_CLUD64, a, angle, luz, 3, 0.9f);
        }
        if (rand_fps_check(completo ? 2 : 3))
        {
            Vector(0.2f, 1.f, 0.1f, b);
            PontoNoCorpo(o, 10.f, 150.f, 40.f, a);
            CreateParticle(BITMAP_BUBBLE, a, angle, b, 1);
        }
        Vector(0.1f, 0.6f, 0.1f, b);
        CreateSprite(BITMAP_LIGHT, peito, 2.5f, b, dono);
    }
    else if (armadura >= 256 && armadura <= 258)
    {
        // Black Xmas / Christmas Black: nevando em cima do personagem + leve brilho frio
        Vector(0.9f, 0.95f, 1.f, luz);
        const int flocos = completo ? 2 : 1;
        for (int i = 0; i < flocos; ++i)
        {
            if (rand_fps_check(2))
            {
                PontoNoCorpo(o, 260.f, 330.f, 90.f, a);
                CreateParticle(Random::Rand() % 2 ? BITMAP_SNOW_EFFECT_1 : BITMAP_SNOW_EFFECT_2, a, angle, luz, 7, 0.2f);
            }
        }
        if (rand_fps_check(8))
        {
            Vector(0.6f, 0.8f, 1.f, luz);
            PontoNoCorpo(o, 30.f, 200.f, 55.f, a);
            CreateParticle(BITMAP_SHINY, a, angle, luz, 4, 0.6f);
        }
        if (completo && rand_fps_check(14))
        {
            Vector(0.35f, 0.45f, 0.6f, luz);
            PontoNoCorpo(o, 0.f, 20.f, 40.f, a);
            CreateParticle(BITMAP_CLUD64, a, angle, luz, 3, 0.6f); // nevoa gelada nos pes
        }
        Vector(0.3f, 0.4f, 0.6f, luz);
        CreateSprite(BITMAP_LIGHT, peito, 1.8f, luz, dono);
    }
    else if (armadura >= 129 && armadura <= 132)
    {
        // Legacy / Smoke: chamas espalhadas pelo corpo todo
        const int chamas = completo ? 3 : 2;
        Vector(1.f, 1.f, 1.f, luz);
        for (int i = 0; i < chamas; ++i)
        {
            if (rand_fps_check(andando ? 2 : 3))
            {
                PontoNoCorpo(o, 30.f, 190.f, 45.f, a);
                CreateParticle(BITMAP_FIRE, a, angle, luz, Random::RangeInt(0, 3));
            }
        }
        if (rand_fps_check(4))
        {
            Vector(1.f, 0.6f, 0.3f, luz);
            PontoNoCorpo(o, 40.f, 190.f, 45.f, a);
            CreateParticle(BITMAP_SPARK, a, angle, luz);
        }
        Vector(0.9f, 0.4f, 0.1f, luz);
        CreateSprite(BITMAP_LIGHT, peito, 2.5f, luz, dono);
    }
    else if (armadura == 100 || armadura == 101)
    {
        // Celestial: orbes dourados girando em volta do corpo + estrelas piscando
        Vector(1.f, 0.8f, 0.3f, luz);
        const int orbes = completo ? 4 : 3;
        const float giro = static_cast<float>(std::fmod(WorldTime * 0.003, 6.28318));
        for (int i = 0; i < orbes; ++i)
        {
            const float ang = giro + 6.28318f * static_cast<float>(i) / static_cast<float>(orbes);
            VectorCopy(o->Position, a);
            a[0] += std::cos(ang) * 70.f;
            a[1] += std::sin(ang) * 70.f;
            a[2] += 110.f + std::sin(giro * 2.f + static_cast<float>(i)) * 50.f;
            CreateSprite(BITMAP_LIGHT, a, 1.3f, luz, dono);
            CreateSprite(BITMAP_SHINY + 1, a, 0.7f, luz, dono, static_cast<float>(Random::Rand() % 360));
            if (rand_fps_check(4))
            {
                CreateParticle(BITMAP_SPARK, a, angle, luz); // rastro do orbe
            }
        }
        if (rand_fps_check(completo ? 3 : 4))
        {
            PontoNoCorpo(o, 20.f, 210.f, 55.f, a);
            CreateParticle(BITMAP_SHINY, a, angle, luz, 4, 1.1f);
        }
        Vector(0.7f, 0.55f, 0.2f, b);
        CreateSprite(BITMAP_LIGHT, peito, 3.0f, b, dono);
    }
}
// Zodiaco negro (Surplice): aura de fumaca negra em volta do corpo todo + brasas e faiscas vermelhas subindo
// + "flashs" vermelhos estourando pelo corpo + brasa pulsando no peito. Mais forte a cada peca.
void ZodiacoNegro(const OBJECT* o, int pecas, bool andando)
{
    vec3_t a, luz, peito, angle;
    VectorCopy(o->Angle, angle);
    VectorCopy(o->Position, peito);
    peito[2] += 120.f;
    auto* dono = const_cast<OBJECT*>(o);
    const bool completo = pecas >= 5;

    // aura negra: nuvens negras opacas em volta do corpo todo, varias por segundo
    vec3_t negra;
    Vector(0.02f, 0.015f, 0.015f, negra);
    const int nuvens = completo ? 3 : (pecas >= 3 ? 2 : 1);
    for (int i = 0; i < nuvens; ++i)
    {
        if (rand_fps_check(andando ? 2 : 3))
        {
            Puff(o, 0.f, 0.f, static_cast<float>(Random::Rand() % 170 + 10), 45.f, negra, 2.6f, 76);
        }
    }
    if (rand_fps_check(andando ? 2 : 4))
    {
        Puff(o, 0.f, 0.f, 4.f, 45.f, negra, 3.2f, 76); // nevoa negra rastejando nos pes
    }

    // brasas vermelhas: pedacos de fogo que sobem pelo corpo
    const int brasas = completo ? 4 : (pecas >= 3 ? 3 : 2);
    for (int i = 0; i < brasas; ++i)
    {
        if (rand_fps_check(2))
        {
            Vector(1.f, 0.12f + static_cast<float>(Random::Rand() % 18) * 0.01f, 0.04f, luz);
            PontoNoCorpo(o, 10.f, 210.f, 45.f, a);
            CreateParticle(BITMAP_FIRE, a, angle, luz, 17, 0.38f + static_cast<float>(Random::Rand() % 25) * 0.01f);
        }
    }
    // faiscas vermelhas
    const int faiscas = completo ? 3 : 2;
    for (int i = 0; i < faiscas; ++i)
    {
        if (rand_fps_check(2))
        {
            Vector(1.f, 0.15f, 0.05f, luz);
            PontoNoCorpo(o, 30.f, 200.f, 45.f, a);
            CreateParticle(BITMAP_SPARK, a, angle, luz);
        }
    }
    // flash: estouro vermelho forte num ponto do corpo, com chuva de faiscas
    if (rand_fps_check(completo ? 10 : 18))
    {
        PontoNoCorpo(o, 40.f, 190.f, 35.f, a);
        Vector(1.f, 0.12f, 0.05f, luz);
        CreateSprite(BITMAP_LIGHT, a, 4.5f, luz, dono);
        CreateParticle(BITMAP_SHINY, a, angle, luz, 4, 2.2f);
        for (int k = 0; k < 6; ++k)
        {
            CreateParticle(BITMAP_SPARK, a, angle, luz);
        }
    }
    // aura vermelha escura pulsando no corpo (fundo da fumaca negra)
    const float pulso = (std::sin(static_cast<float>(WorldTime) * 0.005f) + 1.f) * 0.5f;
    Vector(0.6f + pulso * 0.4f, 0.05f + pulso * 0.05f, 0.02f, luz);
    CreateSprite(BITMAP_LIGHT, peito, 2.2f + pulso * 1.2f + (completo ? 1.0f : 0.f), luz, dono);
    VectorCopy(o->Position, a);
    a[2] += 40.f;
    Vector(0.35f + pulso * 0.2f, 0.03f, 0.01f, luz);
    CreateSprite(BITMAP_LIGHT, a, 2.5f + (completo ? 1.0f : 0.f), luz, dono);
}

// Zodiaco de ouro (Cloth): brilho dourado + estrelinhas douradas subindo.
void ZodiacoOuro(const OBJECT* o, int pecas, bool andando)
{
    vec3_t a, luz, peito, angle;
    VectorCopy(o->Angle, angle);
    VectorCopy(o->Position, peito);
    peito[2] += 120.f;
    auto* dono = const_cast<OBJECT*>(o);
    const bool completo = pecas >= 5;

    Vector(1.f, 0.82f, 0.35f, luz);
    if (rand_fps_check(completo ? 2 : (pecas >= 3 ? 3 : 5)))
    {
        PontoNoCorpo(o, 20.f, 210.f, 50.f, a);
        CreateParticle(BITMAP_SHINY, a, angle, luz, 4, 0.9f);
    }
    if (pecas >= 3 && rand_fps_check(andando ? 4 : 6))
    {
        PontoNoCorpo(o, 40.f, 190.f, 40.f, a);
        CreateParticle(BITMAP_SPARK, a, angle, luz);
    }
    const float pulso = (std::sin(static_cast<float>(WorldTime) * 0.003f) + 1.f) * 0.5f;
    Vector(0.55f + pulso * 0.2f, 0.42f + pulso * 0.15f, 0.12f, luz);
    CreateSprite(BITMAP_LIGHT, peito, 2.0f + pulso * 0.6f + (completo ? 0.8f : 0.f), luz, dono);
}
} // namespace

void SpawnSmoke(const CHARACTER* c, const OBJECT* o)
{
    if (c == nullptr || o == nullptr || !o->Live)
    {
        return;
    }

    SpawnRastros(c, o);
    Eminence::Titulos::SpawnCoroa(c, o);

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
    Pet pets[31];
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
            else if (sscanf(linha, "pet %d %d %d %f %f", &n, &p, &q, &c, &d) == 5 && n >= 200 && n <= 230)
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
    return Get().pets[numero >= 200 && numero <= 230 ? numero - 200 : 0];
}
} // namespace Eminence::Ajustes
