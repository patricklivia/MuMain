#include "stdafx.h"
#include "UI/HUD/EminenceEventosWindow.h"

#include "Audio/DSPlaySound.h"
#include "Core/Utilities/StringUtils.h"
#include "Eminence/Eventos.h"
#include "UI/Core/WindowSystem.h"
#include "UI/RmlBridge/RmlDocumentVisibility.h"
#include "UI/RmlBridge/RmlNativeTextSize.h"
#include "UI/RmlBridge/RmlPointer.h"
#include "UI/RmlBridge/RmlSyncField.h"

#include <RmlUi/Core/ElementDocument.h>

using namespace mu::ui::window;

namespace
{
constexpr unsigned long long kIntervaloPedidoMs = 30000;

Rml::String U8(const std::wstring& texto)
{
    return StringUtils::WideToNarrow(texto.c_str());
}

bool PassaNoFiltro(const Eminence::Eventos::Linha& l, int filtro)
{
    using Eminence::Eventos::Categoria;
    switch (filtro)
    {
    case 1: return l.Tipo == Categoria::Invasao;
    case 2: return l.Tipo == Categoria::Boss;
    case 3: return l.Tipo == Categoria::Evento;
    default: return true;
    }
}
} // namespace

CEminenceEventosWindow::~CEminenceEventosWindow()
{
    Release();
}

bool CEminenceEventosWindow::Create(CManager* pNewUIMng)
{
    if (pNewUIMng == nullptr)
    {
        return false;
    }

    m_pNewUIMng = pNewUIMng;
    m_pNewUIMng->AddUIObj(INTERFACE_EMINENCE_EVENTOS, this);
    m_RmlView.Ensure();
    Show(false);
    return true;
}

void CEminenceEventosWindow::Release()
{
    if (m_pNewUIMng)
    {
        m_pNewUIMng->RemoveUIObj(this);
        m_pNewUIMng = nullptr;
    }
    m_RmlView.Release();
}

void CEminenceEventosWindow::OpeningProcess()
{
    Eminence::Eventos::PedirEstado();
    m_ProximoPedido = GetTickCount64() + kIntervaloPedidoMs;
    m_UltimoSegundo = -1;
}

bool CEminenceEventosWindow::UpdateMouseEvent()
{
    // Os botoes (filtros e X) sao do RmlUi; o clique sobre o painel nao passa para o jogo.
    return !UI::RmlBridge::IsPointerOver(m_RmlView.Document());
}

bool CEminenceEventosWindow::UpdateKeyEvent()
{
    if (IsVisible() && IsPress(VK_ESCAPE))
    {
        g_pNewUISystem->Hide(INTERFACE_EMINENCE_EVENTOS);
        PlayBuffer(SOUND_CLICK01);
        return false;
    }
    return true;
}

bool CEminenceEventosWindow::Update()
{
    if (m_PendingClose)
    {
        m_PendingClose = false;
        g_pNewUISystem->Hide(INTERFACE_EMINENCE_EVENTOS);
        PlayBuffer(SOUND_CLICK01);
    }

    if (m_PendingFiltro >= 0)
    {
        SyncField(m_RmlView.Binder(), &EminenceEventosRmlModel::filtro, "filtro", m_PendingFiltro);
        m_PendingFiltro = -1;
        m_UltimoSegundo = -1; // refaz a lista ja
        PlayBuffer(SOUND_CLICK01);
    }

    if (IsVisible() && GetTickCount64() >= m_ProximoPedido)
    {
        Eminence::Eventos::PedirEstado();
        m_ProximoPedido = GetTickCount64() + kIntervaloPedidoMs;
    }

    SyncRmlModel();
    return true;
}

bool CEminenceEventosWindow::Render()
{
    return true; // tudo e RmlUi
}

void CEminenceEventosWindow::BindRmlModel(Rml::DataModelConstructor& c, EminenceEventosRmlModel& model)
{
    c.Bind("text_px", &model.textPx);
    c.Bind("filtro", &model.filtro);
    c.Bind("nota", &model.nota);

    auto row = c.RegisterStruct<EminenceEventoRow>();
    row.RegisterMember("nome", &EminenceEventoRow::nome);
    row.RegisterMember("situacao", &EminenceEventoRow::situacao);
    row.RegisterMember("contagem", &EminenceEventoRow::contagem);
    row.RegisterMember("horarios", &EminenceEventoRow::horarios);
    row.RegisterMember("local", &EminenceEventoRow::local);
    row.RegisterMember("premio", &EminenceEventoRow::premio);
    row.RegisterMember("ativo", &EminenceEventoRow::ativo);
    row.RegisterMember("apagado", &EminenceEventoRow::apagado);
    c.RegisterArray<std::vector<EminenceEventoRow>>();
    c.Bind("rows", &model.rows);

    c.BindEventCallback("eventos_fechar", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
                        { m_PendingClose = true; });
    c.BindEventCallback("eventos_filtro",
                        [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args)
                        {
                            if (args.size() == 1)
                            {
                                m_PendingFiltro = args[0].Get<int>(0);
                            }
                        });
}

void CEminenceEventosWindow::SyncRmlModel()
{
    m_RmlView.Ensure();
    if (!m_RmlView.Document())
    {
        return;
    }

    UI::RmlBridge::SyncDocumentVisibilityInFront(m_RmlView.Document(), IsVisible());
    if (!IsVisible())
    {
        return;
    }

    UI::RmlBridge::SyncNativeTextSize(m_RmlView.Binder());

    // As contagens mudam de segundo em segundo; a lista so e refeita quando o segundo vira.
    const long long segundo = static_cast<long long>(GetTickCount64() / 1000);
    if (segundo != m_UltimoSegundo)
    {
        m_UltimoSegundo = segundo;
        RebuildRows();
    }
}

void CEminenceEventosWindow::RebuildRows()
{
    using namespace Eminence::Eventos;
    auto& model = m_RmlView.GetModel();

    std::vector<EminenceEventoRow> rows;
    for (const Linha& l : MontarLinhas())
    {
        if (!PassaNoFiltro(l, model.filtro))
        {
            continue;
        }

        EminenceEventoRow r;
        r.nome = U8(l.Nome);
        r.horarios = U8(l.Horarios);
        r.local = U8(l.Local);
        r.premio = U8(l.Premio);
        r.ativo = l.Ativo;

        if (!l.Sincronizado)
        {
            r.situacao = "AGUARDANDO SINCRONIZAÇÃO";
            r.apagado = true;
        }
        else if (l.Desligado)
        {
            r.situacao = "DESLIGADO NO SERVIDOR";
            r.apagado = true;
        }
        else if (l.ForaDaTemporada)
        {
            r.situacao = "FORA DA TEMPORADA";
            r.apagado = true;
        }
        else if (l.Ativo)
        {
            r.situacao = l.Segundos >= 0 ? "ACONTECENDO · TERMINA EM" : "ACONTECENDO AGORA";
        }
        else
        {
            r.situacao = l.Segundos >= 0 ? "COMEÇA EM" : "AGUARDANDO O SERVIDOR";
            r.apagado = l.Segundos < 0;
        }

        if (l.Sincronizado && l.Segundos >= 0 && !l.ForaDaTemporada && !l.Desligado)
        {
            r.contagem = U8(FormatarContagem(l.Segundos));
        }

        rows.push_back(std::move(r));
    }

    Rml::String nota;
    if (!TemEstado())
    {
        nota = "Aguardando sincronização com o servidor...";
    }
    else if (SegundosDesdeEstado() > 90)
    {
        nota = "Sem resposta do servidor há mais de 1 min · horários podem estar desatualizados";
    }
    else
    {
        nota = "Horário de Brasília · atualizado pelo servidor";
    }

    if (nota != model.nota)
    {
        model.nota = nota;
        m_RmlView.MarkDirty("nota");
    }
    if (rows != model.rows)
    {
        model.rows = std::move(rows);
        m_RmlView.MarkDirty("rows");
    }
}
