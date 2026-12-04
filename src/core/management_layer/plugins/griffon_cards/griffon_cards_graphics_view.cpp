#include "griffon_cards_graphics_view.h"

#include "griffon_card_item.h"
#include "griffon_cards_model.h"

#include <business_layer/model/text/text_model_group_item.h>
#include <business_layer/templates/text_template.h>
#include <ui/modules/cards/cards_graphics_scene.h>


namespace Ui {

namespace {

/**
 * @brief Cet élément du modèle a-t-il une carte ?
 */
bool hasCard(const QModelIndex& _index)
{
    const auto model = qobject_cast<const BusinessLayer::GriffonCardsModel*>(_index.model());
    if (model == nullptr) {
        return false;
    }

    const auto item = model->itemForIndex(_index);
    if (item == nullptr || item->parent() == nullptr) {
        return false;
    }

    switch (item->type()) {
    case BusinessLayer::TextModelItemType::Folder: {
        return true;
    }

    case BusinessLayer::TextModelItemType::Group: {
        return static_cast<BusinessLayer::TextModelGroupItem*>(item)->groupType()
            == BusinessLayer::TextGroupType::Scene;
    }

    default: {
        return false;
    }
    }
}

} // namespace


GriffonCardsGraphicsView::GriffonCardsGraphicsView(QWidget* _parent)
    : CardsGraphicsView(new CardsGraphicsScene(_parent), _parent)
{
}

bool GriffonCardsGraphicsView::excludeFromFlatIndex(const QModelIndex& _index) const
{
    //
    // La racine est comptée par le moteur (index invalide), tout le reste n'est compté que s'il a
    // une carte : l'ordre des cartes doit correspondre exactement à celui des scènes
    //
    if (!_index.isValid()) {
        return false;
    }
    return !hasCard(_index);
}

AbstractCardItem* GriffonCardsGraphicsView::createCardFor(const QModelIndex& _index) const
{
    if (!hasCard(_index)) {
        return nullptr;
    }
    return new GriffonCardItem;
}

} // namespace Ui
