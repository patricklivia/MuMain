#pragma once

// Eminence: roleta por temporada (tecla Y). Dados e giro em Eminence/Roleta; o sorteio e do servidor,
// a luz da roda so anda ate a casa que o servidor mandou.

#include "UI/Core/WindowObject.h"
#include "UI/Core/WindowManager.h"
#include "UI/HUD/EminenceRoletaRmlModel.h"
#include "UI/Inventory/ItemCameraTarget.h"
#include "UI/RmlBridge/RmlThemedView.h"

#include <memory>

namespace Rml
{
class ElementDocument;
}

namespace mu::ui::window
{
class CEminenceRoletaWindow : public CObject
{
private:
    CManager* m_pNewUIMng = nullptr;

    void BindRmlModel(Rml::DataModelConstructor& c, EminenceRoletaRmlModel& model);
    UI::RmlBridge::ThemedView<EminenceRoletaRmlModel> m_RmlView{"eminence_roleta",
        [this](Rml::DataModelConstructor& c, EminenceRoletaRmlModel& model) { BindRmlModel(c, model); },
        {{"Data/Interface/RmlUi/eminence_roleta.rml"}}};
    std::unique_ptr<UI::Items::ItemCameraTarget> m_ItemTarget;

    bool m_PendingClose = false;
    bool m_PendingGirar = false;

    // animacao da luz
    bool m_Girando = false;
    int m_Luz = -1;
    int m_Premio = -1;
    int m_PassosRestantes = -1; // -1 = ainda esperando o servidor
    unsigned long long m_ProximoPasso = 0;
    unsigned long long m_InicioGiro = 0;
    int m_Intervalo = 70;
    bool m_TemResultadoGuardado = false;
    std::wstring m_TextoResultado;

public:
    CEminenceRoletaWindow() = default;
    ~CEminenceRoletaWindow() override;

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
    void ComecarGiro();
    void AndarLuz();
    void SyncRmlModel();
    void DesenharItens(const Rml::Vector2f& offset, const Rml::Vector2f& size);
};
} // namespace mu::ui::window
