#pragma once

#include <interfaces/ui/i_document_view.h>
#include <ui/widgets/widget/widget.h>

namespace BusinessLayer {
class ScreenplayTextModel;
}

namespace Ui {

/**
 * @brief GRIFFON : vue « Cartes » du scénario
 *
 * Tableau de cartes (une par scène, regroupées par acte / séquence) + panneau latéral
 * d'édition de la carte sélectionnée (titre, en-tête, résumé en beats, couleur, numéro, jour,
 * tags). Tout est lu et écrit directement dans le modèle de texte partagé avec l'éditeur.
 */
class GriffonCardsView : public Widget, public IDocumentView
{
    Q_OBJECT

public:
    explicit GriffonCardsView(QWidget* _parent = nullptr);
    ~GriffonCardsView() override;

    /**
     * @brief Implémentation de l'interface de vue de document
     */
    /** @{ */
    QWidget* asQWidget() override;
    void setEditingMode(ManagementLayer::DocumentEditingMode _mode) override;
    void setCurrentModelIndex(const QModelIndex& _index) override;
    /** @} */

    /**
     * @brief Réglages
     */
    void reconfigure(const QStringList& _changedSettingsKeys);
    void loadViewSettings();
    void saveViewSettings();

    /**
     * @brief Modèle de texte du scénario affiché
     */
    void setModel(BusinessLayer::ScreenplayTextModel* _model);

    /**
     * @brief Index (dans le modèle de texte) de la carte sélectionnée
     */
    QModelIndex currentModelIndex() const;

signals:
    /**
     * @brief L'utilisateur a sélectionné une carte (index du modèle de texte)
     */
    void currentModelIndexChanged(const QModelIndex& _index);

protected:
    void resizeEvent(QResizeEvent* _event) override;
    void updateTranslations() override;
    void designSystemChangeEvent(DesignSystemChangeEvent* _event) override;

private:
    class Implementation;
    QScopedPointer<Implementation> d;
};

} // namespace Ui
