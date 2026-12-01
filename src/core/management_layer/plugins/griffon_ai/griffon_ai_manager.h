#pragma once

#include "../manager_plugin_global.h"

#include <interfaces/management_layer/i_document_manager.h>

#include <QObject>
#include <QScopedPointer>

namespace ManagementLayer {

/**
 * @brief GRIFFON : gestionnaire du module IA (squelette)
 *
 * Point d'entrée du plugin. Pour l'instant il ne fait qu'afficher une vue vide ;
 * il sera relié aux signaux IA existants des éditeurs (rephraseTextRequested, etc.)
 * pour les router vers LM Studio ou l'API Claude.
 */
class MANAGER_PLUGIN_EXPORT GriffonAiManager : public QObject, public IDocumentManager
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "app.starc.ManagementLayer.IDocumentManager")
    Q_INTERFACES(ManagementLayer::IDocumentManager)

public:
    explicit GriffonAiManager(QObject* _parent = nullptr);
    ~GriffonAiManager() override;

    QObject* asQObject() override;
    Ui::IDocumentView* view() override;
    Ui::IDocumentView* view(BusinessLayer::AbstractModel* _model) override;
    Ui::IDocumentView* secondaryView() override;
    Ui::IDocumentView* secondaryView(BusinessLayer::AbstractModel* _model) override;
    Ui::IDocumentView* createView(BusinessLayer::AbstractModel* _model) override;
    void resetModels() override;

private:
    class Implementation;
    QScopedPointer<Implementation> d;
};

} // namespace ManagementLayer
