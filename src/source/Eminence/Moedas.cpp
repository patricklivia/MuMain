#include "stdafx.h"
#include "Eminence/Moedas.h"

#include "Engine/Object/ZzzCharacter.h"
#include "Network/Server/WSclient.h"

#include <cwchar>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Eminence::Moedas
{
namespace
{
Valores g_valores;
Bau g_bau;
unsigned long long g_ultimoPedido = 0;
constexpr unsigned long long kIntervaloMs = 20000;

void SendSilently(const wchar_t* command)
{
    if (SocketClient == nullptr || Hero == nullptr)
    {
        return;
    }
    SocketClient->ToGameServer()->SendPublicChatMessage(MU_C16(Hero->ID), MU_C16(command));
}
} // namespace

void PedirMoedas(bool forcar)
{
    const unsigned long long agora = GetTickCount64();
    if (!forcar && g_ultimoPedido != 0 && agora - g_ultimoPedido < kIntervaloMs)
    {
        return;
    }
    g_ultimoPedido = agora;
    SendSilently(L"/moedas");
}

void PedirBau()
{
    SendSilently(L"/bau ?");
}

void TrocarBau(int direcao)
{
    SendSilently(direcao < 0 ? L"/bau -" : L"/bau +");
}

const Valores& Atual()
{
    return g_valores;
}

const Bau& BauAtual()
{
    return g_bau;
}

bool TryHandleServerMessage(const wchar_t* text)
{
    if (text == nullptr)
    {
        return false;
    }

    if (std::wcsncmp(text, L"#EMMO|", 6) == 0)
    {
        long long gold = 0, cash = 0, tickets = 0;
        if (std::swscanf(text + 6, L"%lld|%lld|%lld", &gold, &cash, &tickets) >= 1)
        {
            g_valores.Tem = true;
            g_valores.Gold = gold;
            g_valores.Cash = cash;
            g_valores.Tickets = tickets;
        }
        return true;
    }

    if (std::wcsncmp(text, L"#EMBA|", 6) == 0)
    {
        int atual = 1, limite = 1;
        if (std::swscanf(text + 6, L"%d|%d", &atual, &limite) == 2)
        {
            g_bau.Tem = true;
            g_bau.Atual = atual;
            g_bau.Limite = limite;
        }
        return true;
    }

    return false;
}
} // namespace Eminence::Moedas
