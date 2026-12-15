#include "stdafx.h"
#include "UI/HUD/EminenceRoletaWindow.h"

#include "Audio/DSPlaySound.h"
#include "Core/Utilities/StringUtils.h"
#include "Eminence/Roleta.h"
#include "Engine/Object/ZzzInfomation.h"
#include "Engine/Object/ZzzInventory.h"
#include "UI/Core/WindowSystem.h"
#include "UI/RmlBridge/RmlDocumentVisibility.h"
#include "UI/RmlBridge/RmlElementBox.h"
#include "UI/RmlBridge/RmlNativeTextSize.h"
#include "UI/RmlBridge/RmlPointer.h"
#include "UI/RmlBridge/RmlSyncField.h"

#include <RmlUi/Core/ElementDocument.h>

#include <cmath>
#include <cstdio>

using namespace mu::ui::window;

namespace
{
constexpr unsigned long long kEsperaMaximaMs = 9000; // sem resposta do servidor: para a roda

Rml::String U8(const std::wstring& texto)
{
    return StringUtils::WideToNarrow(texto.c_str());
}

std::wstring NomeDoItem(int tipo)
{
    if (tipo < 0 || ItemAttribute == nullptr)
    {
        return L"Joia custom";
    }
    return ItemAttribute[tipo].Name;
}
} // namespace

CEminenceRoletaWindow::~CEminenceRoletaWindow()
{
    Release();
}

bool CEminenceRoletaWindow::Create(CManager* pNewUIMng)
{
    if (pNewUIMng == nullptr)
    {
        return false;
    }

    m_pNewUIMng = pNewUIMng;
    m_pNewUIMng->AddUIObj(INTERFACE_EMINENCE_ROLETA, this);
    m_ItemTarget = std::make_unique<UI::Items::ItemCameraTarget>(
        [this](const Rml::Vector2f& offset, const Rml::Vector2f& size) { DesenharItens(offset, size); });
    m_RmlView.Ensure();
    Show(false);
    return true;
}

void CEminenceRoletaWindow::Release()
{
    if (m_pNewUIMng)
    {
        m_pNewUIMng->RemoveUIObj(this);
        m_pNewUIMng = nullptr;
    }
    if (m_ItemTarget)
    {
        m_ItemTarget->Disable();
    }
    m_RmlView.Release();
}

void CEminenceRoletaWindow::OpeningProcess()
{
    Eminence::Roleta::PedirDados();
}

bool CEminenceRoletaWindow::UpdateMouseEvent()
{
    return !UI::RmlBridge::IsPointerOver(m_RmlView.Document());
}

bool CEminenceRoletaWindow::UpdateKeyEvent()
{
    if (IsVisible() && IsPress(VK_ESCAPE))
    {
        g_pNewUISystem->Hide(INTERFACE_EMINENCE_ROLETA);
        PlayBuffer(SOUND_CLICK01);
        return false;
    }
    return true;
}

void CEminenceRoletaWindow::ComecarGiro()
{
    const auto& dados = Eminence::Roleta::Atual();
    if (m_Girando || !dados.Tem || !dados.Erro.empty() || dados.Casas.empty())
    {
        return;
    }

    m_Girando = true;
    m_Premio = -1;
    m_PassosRestantes = -1;
    m_Intervalo = 70;
    m_Luz = m_Luz < 0 ? 0 : m_Luz;
    m_InicioGiro = GetTickCount64();
    m_ProximoPasso = m_InicioGiro;
    m_TemResultadoGuardado = false;
    m_TextoResultado.clear();
    Eminence::Roleta::Girar();
    PlayBuffer(SOUND_CLICK01);
}

void CEminenceRoletaWindow::AndarLuz()
{
    const int total = static_cast<int>(Eminence::Roleta::Atual().Casas.size());
    if (!m_Girando || total == 0)
    {
        return;
    }

    // chegou a resposta do servidor?
    Eminence::Roleta::Resultado r;
    if (m_PassosRestantes < 0 && Eminence::Roleta::TomarResultado(r))
    {
        m_TextoResultado = r.Texto;
        if (!r.Ok || r.Casa < 0 || r.Casa >= total)
        {
            m_Girando = false;
            m_Premio = -1;
            return;
        }

        m_Premio = r.Casa;
        // mais duas voltas e para na casa sorteada
        m_PassosRestantes = total * 2 + ((r.Casa - m_Luz) % total + total) % total;
    }

    if (m_PassosRestantes < 0 && GetTickCount64() - m_InicioGiro > kEsperaMaximaMs)
    {
        m_Girando = false;
        m_TextoResultado = L"O servidor nao respondeu. Seu cash so e descontado quando a roda para.";
        return;
    }

    const unsigned long long agora = GetTickCount64();
    if (agora < m_ProximoPasso)
    {
        return;
    }

    if (m_PassosRestantes == 0)
    {
        m_Girando = false;
        PlayBuffer(SOUND_GET_ITEM01);
        return;
    }

    m_Luz = (m_Luz + 1) % total;
    if (m_PassosRestantes > 0)
    {
        --m_PassosRestantes;
        // desacelera nas ultimas casas
        if (m_PassosRestantes < total + 2)
        {
            m_Intervalo += 28;
        }
    }
    m_ProximoPasso = agora + static_cast<unsigned long long>(m_Intervalo);
}

bool CEminenceRoletaWindow::Update()
{
    if (m_PendingClose)
    {
        m_PendingClose = false;
        g_pNewUISystem->Hide(INTERFACE_EMINENCE_ROLETA);
        PlayBuffer(SOUND_CLICK01);
    }

    if (m_PendingGirar)
    {
        m_PendingGirar = false;
        ComecarGiro();
    }

    AndarLuz();
    SyncRmlModel();
    return true;
}

bool CEminenceRoletaWindow::Render()
{
    return true; // RmlUi; os itens 3D vao pelo ItemCameraTarget
}

void CEminenceRoletaWindow::DesenharItens(const Rml::Vector2f&, const Rml::Vector2f&)
{
    Rml::ElementDocument* document = m_RmlView.Document();
    if (document == nullptr)
    {
        return;
    }

    const auto& casas = Eminence::Roleta::Atual().Casas;
    Rml::ElementList caixas;
    document->QuerySelectorAll(caixas, ".rl-item-box");
    for (int i = 0; i < static_cast<int>(caixas.size()) && i < static_cast<int>(casas.size()); ++i)
    {
        if (casas[i].Tipo < 0)
        {
            continue;
        }

        Rml::Vector2f offset;
        Rml::Vector2f size;
        if (UI::RmlBridge::DrawnBox(*caixas[i], Rml::BoxArea::Border, offset, size))
        {
            ::RenderItem3D(offset.x, offset.y, size.x, size.y, casas[i].Tipo, 15, 63, 0, i == m_Luz);
        }
    }
}

void CEminenceRoletaWindow::BindRmlModel(Rml::DataModelConstructor& c, EminenceRoletaRmlModel& model)
{
    c.Bind("text_px", &model.textPx);
    c.Bind("temporada", &model.temporada);
    c.Bind("sub", &model.sub);
    c.Bind("saldo", &model.saldo);
    c.Bind("resultado", &model.resultado);
    c.Bind("girando", &model.girando);
    c.Bind("pronto", &model.pronto);

    auto casa = c.RegisterStruct<EminenceRoletaCasaRow>();
    casa.RegisterMember("nome", &EminenceRoletaCasaRow::nome);
    casa.RegisterMember("chance", &EminenceRoletaCasaRow::chance);
    casa.RegisterMember("ganho", &EminenceRoletaCasaRow::ganho);
    casa.RegisterMember("luz", &EminenceRoletaCasaRow::luz);
    casa.RegisterMember("premio", &EminenceRoletaCasaRow::premio);
    casa.RegisterMember("vazio", &EminenceRoletaCasaRow::vazio);
    casa.RegisterMember("x", &EminenceRoletaCasaRow::x);
    casa.RegisterMember("y", &EminenceRoletaCasaRow::y);
    c.RegisterArray<std::vector<EminenceRoletaCasaRow>>();
    c.Bind("casas", &model.casas);

    c.BindEventCallback("roleta_fechar", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
                        { m_PendingClose = true; });
    c.BindEventCallback("roleta_girar", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
                        { m_PendingGirar = true; });
}

void CEminenceRoletaWindow::SyncRmlModel()
{
    m_RmlView.Ensure();
    if (!m_RmlView.Document())
    {
        return;
    }

    UI::RmlBridge::SyncDocumentVisibilityInFront(m_RmlView.Document(), IsVisible());
    if (m_ItemTarget)
    {
        m_ItemTarget->Sync(m_RmlView.Document()->GetElementById("rl_itens"), IsVisible());
    }
    if (!IsVisible())
    {
        return;
    }

    UI::RmlBridge::SyncNativeTextSize(m_RmlView.Binder());

    const auto& d = Eminence::Roleta::Atual();
    auto& model = m_RmlView.GetModel();
    const bool pronto = d.Tem && d.Erro.empty() && !d.Casas.empty();

    Rml::String temporada = !d.Tem ? "CARREGANDO..." : (pronto ? "TEMPORADA " + U8(d.Temporada) : "ROLETA EMINENCE");
    Rml::String sub;
    Rml::String saldo;
    if (pronto)
    {
        sub = "Até " + U8(d.Fim) + " · " + std::to_string(d.Preco) + " cash por giro · peça repetida vira joia custom";
        saldo = "Seu cash: " + std::to_string(d.Saldo);
    }
    else if (d.Tem)
    {
        sub = U8(d.Erro);
    }

    Rml::String resultado;
    if (m_Girando)
    {
        resultado = "Girando...";
    }
    else if (!m_TextoResultado.empty())
    {
        resultado = U8(m_TextoResultado);
    }
    else if (pronto)
    {
        resultado = "Compre cash em mueminence.com.br/cash.html";
    }

    int pesoTotal = 0;
    for (const auto& casa : d.Casas)
    {
        pesoTotal += casa.Peso;
    }

    std::vector<EminenceRoletaCasaRow> casas;
    for (int i = 0; i < static_cast<int>(d.Casas.size()); ++i)
    {
        const auto& casa = d.Casas[i];
        EminenceRoletaCasaRow row;
        row.nome = U8(NomeDoItem(casa.Tipo));
        if (pesoTotal > 0)
        {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d%%", (casa.Peso * 100 + pesoTotal / 2) / pesoTotal);
            row.chance = buf;
        }
        row.ganho = casa.Ganho;
        row.vazio = casa.Tipo < 0;
        row.luz = i == m_Luz && (m_Girando || i == m_Premio);
        row.premio = !m_Girando && i == m_Premio;
        // casas em volta do centro da roda (#rl_roda 440x380, centro 220x190, raio 140), a 1a no alto
        const float angulo = -1.5707963f + 6.2831853f * static_cast<float>(i) / static_cast<float>(d.Casas.size());
        row.x = 220.f + 140.f * std::cos(angulo) - 42.f;
        row.y = 190.f + 140.f * std::sin(angulo) - 48.f;
        casas.push_back(std::move(row));
    }

    auto sync = [this](auto& campo, const auto& valor, const char* nome)
    {
        if (!(campo == valor))
        {
            campo = valor;
            m_RmlView.MarkDirty(nome);
        }
    };
    sync(model.temporada, temporada, "temporada");
    sync(model.sub, sub, "sub");
    sync(model.saldo, saldo, "saldo");
    sync(model.resultado, resultado, "resultado");
    sync(model.girando, m_Girando, "girando");
    sync(model.pronto, pronto, "pronto");
    sync(model.casas, casas, "casas");
}
