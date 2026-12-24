#pragma once

// Eminence: moedas extras no inventario (Gold, Cash e Tickets, alem do Zen) e o numero do bau
// (setas no bau, /bau 1..100). O servidor responde a pedidos escondidos no chat:
//   "/moedas"  -> #EMMO|gold|cash|tickets
//   "/bau ?"   -> #EMBA|atual|limite     (tambem chega depois de "/bau +" e "/bau -")

namespace Eminence::Moedas
{
struct Valores
{
    bool Tem = false;
    long long Gold = 0;
    long long Cash = 0;
    long long Tickets = 0;
};

struct Bau
{
    bool Tem = false;
    int Atual = 1;
    int Limite = 1;
};

// Pede as moedas; com intervalo minimo, para poder ser chamado a cada quadro.
void PedirMoedas(bool forcar = false);
void PedirBau();
void TrocarBau(int direcao); // -1 anterior, +1 proximo

const Valores& Atual();
const Bau& BauAtual();

// true se a linha era das moedas/bau (e entao nao vai para o chat).
bool TryHandleServerMessage(const wchar_t* text);
} // namespace Eminence::Moedas
