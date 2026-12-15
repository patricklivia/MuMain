#pragma once

// Eminence: roleta por temporada (tecla Y). O sorteio, o cash e a entrega ficam no servidor/site;
// o Main so mostra. Pedidos escondidos no chat:
//   "/roleta dados"  -> #EMRL|OK|temporada|fim|preco|saldo|g/n/ganho/peso;...   (ou #EMRL|ERRO|texto)
//   "/roleta girar"  -> #EMRR|OK|casa|repetido|saldo|g/n|texto                   (ou #EMRR|ERRO|texto)

#include <string>
#include <vector>

namespace Eminence::Roleta
{
struct Casa
{
    int Tipo = -1;     // grupo * MAX_ITEM_INDEX + numero; -1 = nada para a classe
    bool Ganho = false; // ja saiu nesta temporada (se sair de novo vira joia)
    int Peso = 0;
};

struct Dados
{
    bool Tem = false;
    std::wstring Erro;
    std::wstring Temporada;
    std::wstring Fim;
    int Preco = 0;
    long long Saldo = 0;
    std::vector<Casa> Casas;
};

struct Resultado
{
    bool Ok = false;
    int Casa = -1;
    bool Repetido = false;
    int PremioTipo = -1;
    std::wstring Texto;
};

void PedirDados();
void Girar();

// true se a linha era da roleta (e entao nao vai para o chat).
bool TryHandleServerMessage(const wchar_t* text);

const Dados& Atual();

// Um resultado de giro que chegou desde a ultima chamada.
bool TomarResultado(Resultado& resultado);
} // namespace Eminence::Roleta
