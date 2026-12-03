#pragma once

// Eminence: Lorencia de Natal (de 1/12 a 6/1). Mapa em Data/World142 e Data/Object142.
// Para testar fora da epoca: arquivo "natal-teste.txt" na pasta do jogo.
namespace Eminence::Natal
{
// Lorencia deve abrir enfeitada agora?
bool LorenciaAtiva();

// Modelos extras do mapa de Natal (slots livres da Lorencia, arquivo ObjectNN.bmd com NN = slot + 1).
const int* SlotsExtras(int& quantidade);
} // namespace Eminence::Natal
