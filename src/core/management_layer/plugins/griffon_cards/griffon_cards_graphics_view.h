#pragma once

#include <ui/modules/cards/cards_graphics_view.h>

namespace Ui {

/**
 * @brief GRIFFON : tableau des cartes du scénario
 *
 * S'appuie sur le moteur de cartes open source de STARC (CardsGraphicsView : disposition,
 * animation, glisser-déposer). Seuls les actes, séquences et scènes ont une carte ; les
 * paragraphes de texte et les beats restent à l'intérieur de leur scène.
 */
class GriffonCardsGraphicsView : public CardsGraphicsView
{
    Q_OBJECT

public:
    explicit GriffonCardsGraphicsView(QWidget* _parent = nullptr);

protected:
    bool excludeFromFlatIndex(const QModelIndex& _index) const override;
    AbstractCardItem* createCardFor(const QModelIndex& _index) const override;
};

} // namespace Ui
