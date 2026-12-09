#include "stdafx.h"
#include "Eminence/Eventos.h"

#include "Engine/Object/ZzzCharacter.h"
#include "Network/Server/WSclient.h"

#include <algorithm>
#include <climits>
#include <cwchar>
#include <map>

namespace Eminence::Eventos
{
namespace
{
// Horario de Brasilia (UTC-3, sem horario de verao desde 2019).
constexpr long long kBrasilia = -3 * 3600;

struct Agenda
{
    const wchar_t* Id;
    const wchar_t* Nome;
    Categoria Tipo;
    const wchar_t* Horarios;
    const wchar_t* Local;
    const wchar_t* Premio;
};

// A agenda oficial, na ordem do painel. Os horarios do servidor vem do proprio servidor;
// aqui ficam so os textos que o jogador le.
const Agenda kAgenda[] = {
    {L"naruto", L"Invasão Naruto", Categoria::Invasao, L"A cada 2 h: 21:45, 23:45, 01:45... · 30 min",
     L"Vila Shinobi · /move naruto · boss Madara", L"Cada ninja: 1 Caixa Naruto · Madara: 5 Caixas"},
    {L"shinobi", L"Defesa Shinobi", Categoria::Invasao, L"A cada 2 h: 22:45, 00:45, 02:45...",
     L"Vila Shinobi · /move naruto", L"Derrote o Assassino de Sangue: Caixa Naruto"},
    {L"natal", L"Papai Noel Sombrio", Categoria::Invasao, L"20/11 a 06/01 · a cada 2 h: 22:15, 00:15... · 30 min",
     L"Lorencia · /move Lorencia", L"6 Caixas de Natal"},
    {L"golden", L"Invasão Golden", Categoria::Invasao, L"21:30, 01:30, 05:30, 09:30, 13:30, 17:30 · 30 min",
     L"Lorencia, Noria, Devias, Atlans e Tarkan", L"Golden Dragon em Lorencia, Noria ou Devias"},
    {L"reddragon", L"Red Dragon", Categoria::Invasao, L"22:30, 02:30, 06:30, 10:30, 14:30, 18:30 · 30 min",
     L"Lorencia, Noria ou Devias", L"Cinco dragões na cidade sorteada"},
    {L"whitewizard", L"White Wizard", Categoria::Invasao, L"23:30, 03:30, 07:30, 11:30, 15:30, 19:30 · 30 min",
     L"Lorencia, Noria ou Devias", L"Mago e ogros juntos na cidade sorteada"},
    {L"lilith", L"Lilith", Categoria::Boss, L"21:30, 02:30, 07:30, 12:30, 17:30 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"dragao", L"Dragão Vermelho", Categoria::Boss, L"22:30, 03:30, 08:30, 13:30, 18:30 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"kundun", L"Kundun Demoníaco", Categoria::Boss, L"23:30, 04:30, 09:30, 14:30, 19:30 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"darkness", L"Darkness", Categoria::Boss, L"00:30, 05:30, 10:30, 15:30, 20:30 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"golem", L"Golem Arcano", Categoria::Boss, L"01:30, 06:30, 11:30, 16:30 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"tigr", L"Tigr, o Tigre de Guerra", Categoria::Boss, L"21:00 e 09:00 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"lobisomem", L"Lobisomem Sangrento", Categoria::Boss, L"23:00 e 11:00 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"anubis", L"Anubis", Categoria::Boss, L"01:00 e 13:00 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"diabolic", L"Diabolic", Categoria::Boss, L"03:00 e 15:00 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"centauro", L"Centauro", Categoria::Boss, L"05:00 e 17:00 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"anjoazul", L"Anjo Azul", Categoria::Boss, L"07:00 e 19:00 · 40 min",
     L"Mapa sorteado: Devias, Noria, Lost Tower, Atlans ou Tarkan", L"Quem mata: joia especial, 5 Bless, 5 Soul, 2 Life, 5 Tickets"},
    {L"reidaarena", L"Rei da Arena", Categoria::Evento, L"16:00 e 22:00 · 5 min (avisos 10, 5 e 1 min antes)",
     L"Arena de Fogo · /move arenafogo", L"5 kills (mesma vítima conta até 3): título, 15 Tickets, 5 Bless, 5 Soul"},
    {L"procura", L"Quem Procura Acha", Categoria::Evento, L"A cada 2 h por 30 min (ciclo do servidor)",
     L"Lorencia, Devias, Noria ou Elbeland (dicas a cada 10 min)", L"1º a clicar na Garota dos Fogos: 10 Tickets (/tickets pegar)"},
    {L"quiz", L"Quiz", Categoria::Evento, L"A cada 25 min · 60 s para responder",
     L"Responda com /r resposta", L"1º acerto: 10 WCoin"},
    {L"roleta", L"Roleta Russa", Categoria::Evento, L"A cada 3 h com 4+ jogadores online",
     L"/roleta em até 60 s · vai para Lorencia", L"Último vivo: 20 WCoin + 5 por participante (máx. 100)"},
};

struct Estado
{
    wchar_t Situacao = L'?';
    long long Inicio = 0;
    long long Fim = 0;
    long long Proxima = 0;
    std::wstring Mapa;
};

std::map<std::wstring, Estado> g_estados;
long long g_agoraServidor = 0;   // hora do servidor (Unix UTC) quando a resposta chegou
ULONGLONG g_tickResposta = 0;     // GetTickCount64() quando a resposta chegou

long long AgoraServidor()
{
    if (g_agoraServidor == 0)
    {
        return 0;
    }
    return g_agoraServidor + static_cast<long long>((GetTickCount64() - g_tickResposta) / 1000);
}

// Proximo 16:00 ou 22:00 de Brasilia depois de "agora" (Unix UTC).
long long ProximoReiDaArena(long long agora)
{
    const long long local = agora + kBrasilia;
    const long long dia = local - (local % 86400);
    long long melhor = 0;
    for (int d = 0; d <= 1 && melhor == 0; ++d)
    {
        for (int hora : {16, 22})
        {
            const long long t = dia + d * 86400LL + hora * 3600LL - kBrasilia;
            if (t > agora)
            {
                melhor = t;
                break;
            }
        }
    }
    return melhor;
}

// 20/11 a 06/01 (inclusive), na data de Brasilia.
bool TemporadaDeNatal(long long agora)
{
    // Dias desde 1970 -> ano/mes/dia (algoritmo civil de Howard Hinnant), sem depender do fuso do PC.
    long long z = (agora + kBrasilia) / 86400 + 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const long long doe = z - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    const int dia = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    const int mes = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    return (mes == 11 && dia >= 20) || mes == 12 || (mes == 1 && dia <= 6);
}

void SendSilently(const wchar_t* command)
{
    if (SocketClient == nullptr || Hero == nullptr)
    {
        return;
    }
    SocketClient->ToGameServer()->SendPublicChatMessage(MU_C16(Hero->ID), MU_C16(command));
}
} // namespace

void PedirEstado()
{
    SendSilently(L"/eventos");
}

bool TemEstado()
{
    return g_agoraServidor != 0;
}

long long SegundosDesdeEstado()
{
    return g_agoraServidor == 0 ? -1 : static_cast<long long>((GetTickCount64() - g_tickResposta) / 1000);
}

bool TryHandleServerMessage(const wchar_t* text)
{
    // "#EMEV|" comeca a lista nova; "#EMEV+|" continua a mesma lista (o servidor corta a linha
    // em pedacos de ate ~230 letras, porque uma mensagem do jogo nao cabe mais que isso).
    static constexpr wchar_t Prefix[] = L"#EMEV|";
    static constexpr wchar_t PrefixMais[] = L"#EMEV+|";
    if (text == nullptr)
    {
        return false;
    }
    const bool continuacao = std::wcsncmp(text, PrefixMais, 7) == 0;
    if (!continuacao && std::wcsncmp(text, Prefix, 6) != 0)
    {
        return false;
    }

    const wchar_t* p = text + (continuacao ? 7 : 6);
    long long agora = 0;
    if (std::swscanf(p, L"%lld", &agora) != 1 || agora <= 0)
    {
        return true; // linha do painel, mas quebrada: some do chat e nao muda nada
    }

    p = std::wcschr(p, L'|');
    std::map<std::wstring, Estado> novos;
    if (continuacao)
    {
        novos = g_estados;
    }
    while (p != nullptr && *p != L'\0')
    {
        ++p; // pula '|' ou ';'
        const wchar_t* fim = std::wcschr(p, L';');
        const std::wstring item = fim ? std::wstring(p, fim) : std::wstring(p);
        p = fim;

        // id,estado,inicio,fim,proxima,mapa
        std::vector<std::wstring> campos;
        size_t ini = 0;
        for (size_t i = 0; i <= item.size(); ++i)
        {
            if (i == item.size() || item[i] == L',')
            {
                campos.push_back(item.substr(ini, i - ini));
                ini = i + 1;
            }
        }
        if (campos.size() < 6 || campos[0].empty() || campos[1].empty())
        {
            continue;
        }

        Estado e;
        e.Situacao = campos[1][0];
        e.Inicio = std::wcstoll(campos[2].c_str(), nullptr, 10);
        e.Fim = std::wcstoll(campos[3].c_str(), nullptr, 10);
        e.Proxima = std::wcstoll(campos[4].c_str(), nullptr, 10);
        e.Mapa = campos[5];
        novos[campos[0]] = e;
    }

    g_estados = std::move(novos);
    g_agoraServidor = agora;
    g_tickResposta = GetTickCount64();
    return true;
}

std::vector<Linha> MontarLinhas()
{
    const long long agora = AgoraServidor();
    std::vector<Linha> linhas;
    for (const auto& a : kAgenda)
    {
        Linha l;
        l.Id = a.Id;
        l.Nome = a.Nome;
        l.Tipo = a.Tipo;
        l.Horarios = a.Horarios;
        l.Local = a.Local;
        l.Premio = a.Premio;

        const auto it = g_estados.find(a.Id);
        if (agora != 0 && it != g_estados.end())
        {
            const Estado& e = it->second;
            l.Sincronizado = true;
            l.Desligado = e.Situacao == L'x';
            l.Ativo = e.Situacao == L'1';
            if (l.Ativo)
            {
                if (!e.Mapa.empty())
                {
                    l.Local = e.Mapa;
                }
                if (e.Fim > agora)
                {
                    l.Segundos = e.Fim - agora;
                }
            }
            else if (!l.Desligado)
            {
                long long proxima = e.Proxima;
                if (l.Id == L"reidaarena")
                {
                    proxima = ProximoReiDaArena(agora);
                }
                if (proxima > agora)
                {
                    l.Segundos = proxima - agora;
                }
            }

            if (l.Id == L"natal" && !l.Ativo && !TemporadaDeNatal(agora))
            {
                l.ForaDaTemporada = true;
                l.Segundos = -1;
            }
        }
        linhas.push_back(std::move(l));
    }

    // Acontecendo primeiro; depois o que comeca antes; sem contagem por ultimo.
    std::stable_sort(linhas.begin(), linhas.end(), [](const Linha& x, const Linha& y) {
        if (x.Ativo != y.Ativo)
        {
            return x.Ativo;
        }
        const long long sx = x.Segundos < 0 ? LLONG_MAX : x.Segundos;
        const long long sy = y.Segundos < 0 ? LLONG_MAX : y.Segundos;
        return sx < sy;
    });
    return linhas;
}

std::wstring FormatarContagem(long long segundos)
{
    if (segundos < 0)
    {
        segundos = 0;
    }
    const long long dias = segundos / 86400;
    const long long h = (segundos % 86400) / 3600;
    const long long m = (segundos % 3600) / 60;
    const long long s = segundos % 60;
    wchar_t buf[48];
    if (dias > 0)
    {
        swprintf(buf, 48, L"%lldd %02lld:%02lld:%02lld", dias, h, m, s);
    }
    else
    {
        swprintf(buf, 48, L"%02lld:%02lld:%02lld", h, m, s);
    }
    return buf;
}
} // namespace Eminence::Eventos
