#pragma once

#include <interfaces/ui/i_document_view.h>

#include <QWidget>

class QLabel;

namespace Ui {

/**
 * @brief GRIFFON : panneau IA (squelette)
 *
 * Futur contenu : choix du fournisseur (LM Studio localhost:1234 ou API Claude),
 * zone de prompt, actions sur la sélection du scénario.
 */
class GriffonAiView : public QWidget, public IDocumentView
{
    Q_OBJECT

public:
    explicit GriffonAiView(QWidget* _parent = nullptr);
    ~GriffonAiView() override;

    QWidget* asQWidget() override;

private:
    QLabel* m_placeholder = nullptr;
};

} // namespace Ui
