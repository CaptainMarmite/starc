#pragma once

#include "../manager_plugin_global.h"

#include <interfaces/management_layer/i_document_manager.h>

#include <QObject>
#include <QScopedPointer>

namespace ManagementLayer {

/**
 * @brief GRIFFON : gestionnaire du module de cartes du scénario
 *
 * Chargé par PluginsBuilder pour les vues « Cartes » du scénario et du traitement. Les vues
 * travaillent directement sur le ScreenplayTextModel partagé avec l'éditeur de texte : il n'y a
 * aucune copie des données, donc rien à resynchroniser.
 */
class MANAGER_PLUGIN_EXPORT GriffonCardsManager : public QObject, public IDocumentManager
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "app.starc.ManagementLayer.IDocumentManager")
    Q_INTERFACES(ManagementLayer::IDocumentManager)

public:
    explicit GriffonCardsManager(QObject* _parent = nullptr);
    ~GriffonCardsManager() override;

    /**
     * @brief Implémentation de l'interface de gestionnaire de document
     */
    /** @{ */
    QObject* asQObject() override;
    Ui::IDocumentView* view() override;
    Ui::IDocumentView* view(BusinessLayer::AbstractModel* _model) override;
    Ui::IDocumentView* secondaryView() override;
    Ui::IDocumentView* secondaryView(BusinessLayer::AbstractModel* _model) override;
    Ui::IDocumentView* createView(BusinessLayer::AbstractModel* _model) override;
    void resetModels() override;
    void reconfigure(const QStringList& _changedSettingsKeys) override;
    void bind(IDocumentManager* _manager) override;
    void saveSettings() override;
    void setEditingMode(DocumentEditingMode _mode) override;
    /** @} */

signals:
    /**
     * @brief La carte sélectionnée a changé (pour le navigateur)
     */
    void currentModelIndexChanged(const QModelIndex& _index);

private:
    /**
     * @brief Sélectionner la carte de l'élément choisi dans le navigateur
     */
    Q_SLOT void setCurrentModelIndex(const QModelIndex& _index);

private:
    class Implementation;
    QScopedPointer<Implementation> d;
};

} // namespace ManagementLayer
