#include "stdafx.h"
#include "Eminence/Roleta.h"

#include "Engine/Object/ZzzCharacter.h"
#include "Network/Server/WSclient.h"

#include <cwchar>

namespace Eminence::Roleta
{
namespace
{
Dados g_dados;
Resultado g_resultado;
bool g_temResultado = false;

void SendSilently(const wchar_t* command)
{
    if (SocketClient == nullptr || Hero == nullptr)
    {
        return;
    }
    SocketClient->ToGameServer()->SendPublicChatMessage(MU_C16(Hero->ID), MU_C16(command));
}

std::vector<std::wstring> Dividir(const std::wstring& texto, wchar_t separador, size_t maximo = 0)
{
    std::vector<std::wstring> partes;
    size_t inicio = 0;
    while (true)
    {
        if (maximo != 0 && partes.size() + 1 == maximo)
        {
            partes.push_back(texto.substr(inicio));
            break;
        }

        const size_t pos = texto.find(separador, inicio);
        if (pos == std::wstring::npos)
        {
            partes.push_back(texto.substr(inicio));
            break;
        }
        partes.push_back(texto.substr(inicio, pos - inicio));
        inicio = pos + 1;
    }
    return partes;
}

int Tipo(const std::wstring& grupoNumero)
{
    int grupo = -1, numero = -1;
    if (std::swscanf(grupoNumero.c_str(), L"%d/%d", &grupo, &numero) != 2 || grupo < 0 || numero < 0)
    {
        return -1;
    }
    return grupo * MAX_ITEM_INDEX + numero;
}

void LerDados(const std::wstring& corpo)
{
    // OK|temporada|fim|preco|saldo|casas   ou   ERRO|texto
    const auto p = Dividir(corpo, L'|', 6);
    Dados d;
    d.Tem = true;
    if (p.size() < 6 || p[0] != L"OK")
    {
        d.Erro = p.size() > 1 ? p[1] : L"Roleta indisponivel.";
        g_dados = std::move(d);
        return;
    }

    d.Temporada = p[1];
    d.Fim = p[2];
    d.Preco = static_cast<int>(std::wcstol(p[3].c_str(), nullptr, 10));
    d.Saldo = std::wcstoll(p[4].c_str(), nullptr, 10);
    for (const auto& c : Dividir(p[5], L';'))
    {
        int grupo = -1, numero = -1, ganho = 0, peso = 0;
        if (std::swscanf(c.c_str(), L"%d/%d/%d/%d", &grupo, &numero, &ganho, &peso) == 4)
        {
            Casa casa;
            casa.Tipo = grupo >= 0 && numero >= 0 ? grupo * MAX_ITEM_INDEX + numero : -1;
            casa.Ganho = ganho != 0;
            casa.Peso = peso;
            d.Casas.push_back(casa);
        }
    }
    g_dados = std::move(d);
}

void LerResultado(const std::wstring& corpo)
{
    // OK|casa|repetido|saldo|g/n|texto   ou   ERRO|texto
    const auto p = Dividir(corpo, L'|', 6);
    Resultado r;
    if (p.size() >= 6 && p[0] == L"OK")
    {
        r.Ok = true;
        r.Casa = static_cast<int>(std::wcstol(p[1].c_str(), nullptr, 10));
        r.Repetido = p[2] == L"1";
        r.PremioTipo = Tipo(p[4]);
        r.Texto = p[5];
        g_dados.Saldo = std::wcstoll(p[3].c_str(), nullptr, 10);
        if (!r.Repetido && r.Casa >= 0 && r.Casa < static_cast<int>(g_dados.Casas.size()))
        {
            g_dados.Casas[r.Casa].Ganho = true;
        }
    }
    else
    {
        r.Texto = p.size() > 1 ? p[1] : L"Roleta indisponivel.";
    }
    g_resultado = std::move(r);
    g_temResultado = true;
}
} // namespace

void PedirDados()
{
    SendSilently(L"/roleta dados");
}

void Girar()
{
    SendSilently(L"/roleta girar");
}

bool TryHandleServerMessage(const wchar_t* text)
{
    if (text == nullptr)
    {
        return false;
    }

    if (std::wcsncmp(text, L"#EMRL|", 6) == 0)
    {
        LerDados(text + 6);
        return true;
    }

    if (std::wcsncmp(text, L"#EMRR|", 6) == 0)
    {
        LerResultado(text + 6);
        return true;
    }

    return false;
}

const Dados& Atual()
{
    return g_dados;
}

bool TomarResultado(Resultado& resultado)
{
    if (!g_temResultado)
    {
        return false;
    }
    resultado = g_resultado;
    g_temResultado = false;
    return true;
}
} // namespace Eminence::Roleta
