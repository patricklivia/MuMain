#pragma once

// Eminence: Cavaleiros do Zodiaco. Cada armadura 8/294 a 8/319 e um corpo inteiro (ALLSKIN.bmd),
// feito com o mesmo esqueleto do personagem: quando ela esta vestida, o Main nao desenha cabeca,
// elmo, calca, luvas nem botas (o corpo inteiro ja tem tudo).
//   8/294 a 8/306: versao dourada (13 cavaleiros, na ordem Aries ... Poseidon)
//   8/307 a 8/319: versao negra "macabra" (mesma ordem)

#include "Core/Globals/_enum.h"

namespace Eminence::Zodiaco
{
inline constexpr int PrimeiraArmadura = 294;
inline constexpr int UltimaArmadura = 319;

// true se o modelo da armadura e um corpo inteiro do Zodiaco.
inline bool EhCorpoInteiro(int armorModelType)
{
    return armorModelType >= MODEL_ARMOR + PrimeiraArmadura && armorModelType <= MODEL_ARMOR + UltimaArmadura;
}
} // namespace Eminence::Zodiaco
