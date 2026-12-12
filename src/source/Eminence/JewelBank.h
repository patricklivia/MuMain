#pragma once

// Eminence: banco de joias da conta (janela J, Alt+clique para guardar, sacar com quantidade).
// O servidor (plugin EminenceBancoJoias) responde "/banco dados" com uma mensagem
// "#EMJB|grupo/numero=qtd;..." que e lida aqui e nao aparece no chat.

#include <string>
#include <vector>

namespace Eminence::JewelBank
{
struct Entry
{
    int Type = 0;             // tipo do item no cliente (ITEM_POTION + 13, ...)
    const wchar_t* Alias;     // apelido aceito pelo /sacar e /depositar
    const wchar_t* Name;      // nome mostrado na janela
    long long Count = 0;      // saldo no banco
};

// Todas as joias do banco, na ordem da janela.
const std::vector<Entry>& Entries();

// Ja chegou alguma resposta do servidor desde que a janela abriu?
bool HasData();

// Pede o saldo ao servidor sem aparecer no chat.
void RequestData();

// Le a mensagem do servidor; true se era do banco (e entao nao vai para o chat).
bool TryHandleServerMessage(const wchar_t* text);

// Joia do banco com esse tipo de item, ou nullptr.
const Entry* FindByItemType(int itemType);

// Guarda no banco todas as joias desse tipo que estao na bolsa.
void Deposit(const Entry& entry);

// Abre a caixa "quantas quer tirar?" e saca.
void AskWithdraw(const Entry& entry);

// Joias novas 14/200 a 14/208, que podem ser arrastadas em cima do item.
bool IsSpecialJewelType(int itemType);
} // namespace Eminence::JewelBank

namespace Eminence::JewelBank
{
// A janela de comandos (tecla J) abre mostrando o banco de joias.
void SetWindowShowsBank(bool showsBank);
bool WindowShowsBank();
} // namespace Eminence::JewelBank
