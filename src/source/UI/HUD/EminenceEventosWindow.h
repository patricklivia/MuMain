#pragma once

// Eminence: painel "Invasoes & Eventos" (tecla N). Agenda e textos em Eminence/Eventos;
// o estado ao vivo vem do servidor (comando /eventos, linha escondida #EMEV).

#include "UI/Core/WindowObject.h"
#include "UI/Core/WindowManager.h"
#include "UI/HUD/EminenceEventosRmlModel.h"
#include "UI/RmlBridge/RmlThemedView.h"

namespace Rml
{
class ElementDocument;
}

namespace mu::ui::window
{
class CEminenceEventosWindow : public CObject
{
private:
    CManager* m_pNewUIMng = nullptr;

    void BindRmlModel(Rml::DataModelConstructor& c, EminenceEventosRmlModel& model);
    UI::RmlBridge::ThemedView<EminenceEventosRmlModel> m_RmlView{"eminence_eventos",
        [this](Rml::DataModelConstructor& c, EminenceEventosRmlModel& model) { BindRmlModel(c, model); },
        {{"Data/Interface/RmlUi/eminence_eventos.rml"}}};

    bool m_PendingClose = false;
    int m_PendingFiltro = -1;
    unsigned long long m_ProximoPedido = 0; // GetTickCount64() do proximo /eventos com o painel aberto
    long long m_UltimoSegundo = -1;

public:
    CEminenceEventosWindow() = default;
    ~CEminenceEventosWindow() override;

    bool Create(CManager* pNewUIMng);
    void Release();

    Rml::ElementDocument* GetPlacedDocument() const override { return m_RmlView.Document(); }

    bool UpdateMouseEvent() override;
    bool UpdateKeyEvent() override;
    bool Update() override;
    bool Render() override;
    float GetLayerDepth() override { return 5.0f; }

    void OpeningProcess();

private:
    void SyncRmlModel();
    void RebuildRows();
};
} // namespace mu::ui::window
