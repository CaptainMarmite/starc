#pragma once

#include <ui/modules/cards/abstract_card_item.h>

namespace BusinessLayer {
class TextModelItem;
}

namespace Ui {

/**
 * @brief GRIFFON : carte d'une scène, d'un acte ou d'une séquence du scénario
 *
 * La carte ne stocke aucune donnée : elle lit tout (titre, en-tête, résumé, couleur, numéro,
 * durée) dans l'élément du modèle de texte à chaque affichage, ce qui la garde toujours
 * synchronisée avec l'éditeur.
 */
class GriffonCardItem : public AbstractCardItem
{
public:
    explicit GriffonCardItem(QGraphicsItem* _parent = nullptr);
    ~GriffonCardItem() override;

    /**
     * @brief Type de l'élément graphique, pour qgraphicsitem_cast
     */
    enum { Type = UserType + 40 };
    int type() const override;

    /**
     * @brief Élément du modèle de texte affiché par la carte
     */
    BusinessLayer::TextModelItem* modelItem() const;

    /**
     * @brief Les actes et séquences sont des conteneurs, toujours ouverts
     */
    bool isContainer() const override;
    bool isTopLevel() const override;
    bool isOpened() const override;
    qreal headerHeight() const override;

    /**
     * @brief Une scène ou une séquence peut aller dans n'importe quel acte / séquence
     */
    bool canBeEmbedded(AbstractCardItem* _container) const override;

    /**
     * @brief Filtre de recherche
     */
    bool isFilterAccepted(const QString& _text, bool _isCaseSensitive,
                          int _filterType) const override;

protected:
    /**
     * @brief Au survol, l'info-bulle montre le contenu complet de la scène (titre, résumé et
     *        début du texte), que la carte ne peut afficher qu'en partie
     */
    void hoverEnterEvent(QGraphicsSceneHoverEvent* _event) override;

    void paint(QPainter* _painter, const QStyleOptionGraphicsItem* _option,
               QWidget* _widget) override;

private:
    void paintScene(QPainter* _painter, const QRectF& _rect);
    void paintFolder(QPainter* _painter, const QRectF& _rect);
    void paintInsertionState(QPainter* _painter, const QRectF& _rect);
};

} // namespace Ui
