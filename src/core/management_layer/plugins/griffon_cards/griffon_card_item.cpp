#include "griffon_card_item.h"

#include "griffon_cards_model.h"

#include <business_layer/model/screenplay/text/screenplay_text_model_scene_item.h>
#include <business_layer/model/text/text_model_folder_item.h>
#include <business_layer/model/text/text_model_group_item.h>
#include <business_layer/templates/text_template.h>
#include <ui/design_system/design_system.h>
#include <utils/helpers/color_helper.h>
#include <utils/helpers/image_helper.h>
#include <utils/helpers/text_helper.h>
#include <utils/helpers/time_helper.h>

#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionGraphicsItem>


namespace Ui {

namespace {

const BusinessLayer::GriffonCardsModel* cardsModelFor(const QModelIndex& _index)
{
    return qobject_cast<const BusinessLayer::GriffonCardsModel*>(_index.model());
}

bool isFolder(BusinessLayer::TextModelItem* _item)
{
    return _item != nullptr && _item->type() == BusinessLayer::TextModelItemType::Folder;
}

} // namespace


GriffonCardItem::GriffonCardItem(QGraphicsItem* _parent)
    : AbstractCardItem(_parent)
{
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemSendsScenePositionChanges, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setCacheMode(QGraphicsItem::DeviceCoordinateCache);
    setAcceptHoverEvents(true);
}

GriffonCardItem::~GriffonCardItem() = default;

int GriffonCardItem::type() const
{
    return Type;
}

BusinessLayer::TextModelItem* GriffonCardItem::modelItem() const
{
    const auto index = modelItemIndex();
    const auto model = cardsModelFor(index);
    if (model == nullptr || !index.isValid()) {
        return nullptr;
    }
    return model->itemForIndex(index);
}

bool GriffonCardItem::isContainer() const
{
    return isFolder(modelItem());
}

bool GriffonCardItem::isTopLevel() const
{
    const auto item = modelItem();
    return isFolder(item) && item->parent() != nullptr && item->parent()->parent() == nullptr;
}

bool GriffonCardItem::isOpened() const
{
    return isContainer();
}

qreal GriffonCardItem::headerHeight() const
{
    return isContainer() ? DesignSystem::layout().px(56) : 0.0;
}

bool GriffonCardItem::canBeEmbedded(AbstractCardItem* _container) const
{
    //
    // Les conteneurs sont forcément des actes ou des séquences
    //
    const auto container = qgraphicsitem_cast<GriffonCardItem*>(_container);
    return container != nullptr && container->isContainer();
}

bool GriffonCardItem::isFilterAccepted(const QString& _text, bool _isCaseSensitive,
                                       int _filterType) const
{
    const auto item = modelItem();
    if (item == nullptr) {
        return false;
    }
    return item->isFilterAccepted(_text, _isCaseSensitive, _filterType);
}

void GriffonCardItem::hoverEnterEvent(QGraphicsSceneHoverEvent* _event)
{
    using namespace BusinessLayer;

    QString tooltip;
    const auto item = modelItem();
    if (item != nullptr && item->type() == TextModelItemType::Group) {
        const auto scene = static_cast<ScreenplayTextModelSceneItem*>(item);
        tooltip = QStringLiteral("<b>%1</b>").arg(scene->heading().toHtmlEscaped());
        if (!scene->title().isEmpty()) {
            tooltip += QStringLiteral("<br/><i>%1</i>").arg(scene->title().toHtmlEscaped());
        }
        const auto beats = scene->beats();
        for (const auto& beat : beats) {
            if (!beat.trimmed().isEmpty()) {
                tooltip += QStringLiteral("<br/>• %1").arg(beat.toHtmlEscaped());
            }
        }
        constexpr int kMaxTextLength = 1200;
        auto text = scene->text().simplified();
        if (!text.isEmpty()) {
            if (text.length() > kMaxTextLength) {
                text = text.left(kMaxTextLength) + QStringLiteral("…");
            }
            tooltip += QStringLiteral("<p style='white-space:pre-wrap'>%1</p>")
                           .arg(text.toHtmlEscaped());
        }
        tooltip = QStringLiteral("<div style='max-width:480px'>%1</div>").arg(tooltip);
    } else if (item != nullptr && item->type() == TextModelItemType::Folder) {
        const auto folder = static_cast<TextModelFolderItem*>(item);
        tooltip = QStringLiteral("<b>%1</b>").arg(folder->heading().toHtmlEscaped());
        if (!folder->description().isEmpty()) {
            tooltip += QStringLiteral("<br/>%1").arg(folder->description().toHtmlEscaped());
        }
    }
    setToolTip(tooltip);

    AbstractCardItem::hoverEnterEvent(_event);
}

void GriffonCardItem::paint(QPainter* _painter, const QStyleOptionGraphicsItem* _option,
                            QWidget* _widget)
{
    Q_UNUSED(_option)
    Q_UNUSED(_widget)

    const QRectF backgroundRect = rect().marginsRemoved(DesignSystem::card().shadowMargins());
    if (!backgroundRect.isValid() || modelItem() == nullptr) {
        return;
    }

    _painter->setRenderHint(QPainter::Antialiasing);

    if (isContainer()) {
        paintFolder(_painter, backgroundRect);
    } else {
        paintScene(_painter, backgroundRect);
    }

    paintInsertionState(_painter, backgroundRect);
}

void GriffonCardItem::paintScene(QPainter* _painter, const QRectF& _rect)
{
    using namespace BusinessLayer;

    const auto item = modelItem();
    if (item->type() != TextModelItemType::Group) {
        return;
    }
    const auto scene = static_cast<ScreenplayTextModelSceneItem*>(item);
    const qreal borderRadius = DesignSystem::card().borderRadius();

    //
    // Ombre + fond
    //
    QPixmap backgroundPixmap(_rect.size().toSize());
    backgroundPixmap.fill(Qt::transparent);
    {
        QPainter backgroundPainter(&backgroundPixmap);
        backgroundPainter.setRenderHint(QPainter::Antialiasing);
        backgroundPainter.setPen(Qt::NoPen);
        backgroundPainter.setBrush(DesignSystem::color().background());
        backgroundPainter.drawRoundedRect(QRectF({ 0, 0 }, _rect.size()), borderRadius,
                                          borderRadius);
    }
    const qreal shadowHeight = isSelected() ? DesignSystem::card().maximumShadowBlurRadius()
                                            : DesignSystem::card().minimumShadowBlurRadius();
    const QPixmap shadow
        = ImageHelper::dropShadow(backgroundPixmap, DesignSystem::card().shadowMargins(),
                                  shadowHeight, DesignSystem::color().shadow());
    _painter->drawPixmap(
        _rect.marginsAdded(DesignSystem::card().shadowMargins().toMargins()).topLeft(), shadow);
    _painter->drawPixmap(_rect.topLeft(), backgroundPixmap);

    //
    // Bande de couleur de la scène, à gauche
    //
    const qreal colorStripWidth = DesignSystem::layout().px(6);
    if (scene->color().isValid()) {
        _painter->save();
        QPainterPath clip;
        clip.addRoundedRect(_rect, borderRadius, borderRadius);
        _painter->setClipPath(clip);
        _painter->fillRect(QRectF(_rect.left(), _rect.top(), colorStripWidth, _rect.height()),
                           scene->color());
        _painter->restore();
    }

    //
    // Cadre de sélection
    //
    if (isSelected()) {
        _painter->setPen(QPen(DesignSystem::color().accent(), DesignSystem::layout().px2()));
        _painter->setBrush(Qt::NoBrush);
        _painter->drawRoundedRect(_rect, borderRadius, borderRadius);
    }

    const qreal margin = DesignSystem::layout().px12();
    const QRectF contentRect = _rect.adjusted(colorStripWidth + margin, DesignSystem::layout().px8(),
                                              -margin, -DesignSystem::layout().px8());
    const QColor textColor = DesignSystem::color().onBackground();
    const QColor fadedTextColor = ColorHelper::transparent(textColor, 0.6);

    //
    // Ligne 1 : numéro + en-tête (INT. CUISINE - JOUR)
    //
    QString number;
    if (const auto sceneNumber = scene->number(); sceneNumber.has_value()) {
        number = !sceneNumber->text.isEmpty() ? sceneNumber->text
                                              : sceneNumber->followNumber + sceneNumber->value;
    }
    _painter->setFont(DesignSystem::font().subtitle2());
    const qreal headingLineHeight = TextHelper::fineLineSpacing(_painter->font());
    QRectF headingRect(contentRect.topLeft(), QSizeF(contentRect.width(), headingLineHeight));
    if (!number.isEmpty()) {
        const auto numberWidth = TextHelper::fineTextWidthF(number + " ", _painter->font());
        _painter->setPen(fadedTextColor);
        _painter->drawText(QRectF(headingRect.topLeft(), QSizeF(numberWidth, headingLineHeight)),
                           Qt::AlignLeft | Qt::AlignVCenter, number);
        headingRect.setLeft(headingRect.left() + numberWidth);
    }
    _painter->setPen(textColor);
    _painter->drawText(headingRect, Qt::AlignLeft | Qt::AlignVCenter,
                       TextHelper::elidedText(scene->heading(), _painter->font(),
                                              headingRect.width()));
    qreal top = headingRect.bottom() + DesignSystem::layout().px4();

    //
    // Ligne 2 : titre de la scène, s'il y en a un
    //
    if (!scene->title().isEmpty()) {
        _painter->setFont(DesignSystem::font().subtitle1());
        const QRectF titleRect(contentRect.left(), top, contentRect.width(),
                               TextHelper::fineLineSpacing(_painter->font()));
        _painter->setPen(textColor);
        _painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                           TextHelper::elidedText(scene->title(), _painter->font(),
                                                  titleRect.width()));
        top = titleRect.bottom() + DesignSystem::layout().px4();
    }

    //
    // Pied : durée de la scène
    //
    _painter->setFont(DesignSystem::font().caption());
    const qreal footerHeight = TextHelper::fineLineSpacing(_painter->font());
    const QRectF footerRect(contentRect.left(), contentRect.bottom() - footerHeight,
                            contentRect.width(), footerHeight);
    _painter->setPen(fadedTextColor);
    _painter->drawText(footerRect, Qt::AlignRight | Qt::AlignVCenter,
                       TimeHelper::toString(scene->duration()));

    //
    // Corps : résumé (les beats de la scène), ou à défaut un aperçu du texte
    //
    QString summary = scene->description(QStringLiteral(" "));
    bool isPreview = false;
    if (summary.trimmed().isEmpty()) {
        summary = scene->text();
        isPreview = true;
    }
    _painter->setFont(DesignSystem::font().body2());
    const QRectF summaryRect(contentRect.left(), top, contentRect.width(),
                             footerRect.top() - top - DesignSystem::layout().px4());
    if (summaryRect.height() > 0 && !summary.isEmpty()) {
        _painter->setPen(isPreview ? fadedTextColor : textColor);
        _painter->drawText(summaryRect, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                           TextHelper::elidedText(summary.simplified(), _painter->font(),
                                                  summaryRect));
    }
}

void GriffonCardItem::paintFolder(QPainter* _painter, const QRectF& _rect)
{
    using namespace BusinessLayer;

    const auto folder = static_cast<TextModelFolderItem*>(modelItem());
    const qreal borderRadius = DesignSystem::card().borderRadius();

    //
    // Fond légèrement teinté par la couleur de l'acte / de la séquence
    //
    const QColor folderColor
        = folder->color().isValid() ? folder->color() : DesignSystem::color().onSurface();
    _painter->setPen(isSelected() ? QPen(DesignSystem::color().accent(), DesignSystem::layout().px2())
                                  : QPen(ColorHelper::transparent(folderColor, 0.4),
                                         DesignSystem::layout().px(1)));
    _painter->setBrush(ColorHelper::transparent(folderColor, 0.08));
    _painter->drawRoundedRect(_rect, borderRadius, borderRadius);

    //
    // En-tête : nom + description
    //
    const qreal margin = DesignSystem::layout().px16();
    const QRectF headerRect(_rect.left() + margin, _rect.top(), _rect.width() - margin * 2,
                            headerHeight() - DesignSystem::card().shadowMargins().top());
    _painter->setFont(DesignSystem::font().h6());
    _painter->setPen(DesignSystem::color().onSurface());
    const QString heading = folder->heading();
    const auto headingWidth = std::min(TextHelper::fineTextWidthF(heading, _painter->font()),
                                       headerRect.width());
    _painter->drawText(QRectF(headerRect.topLeft(), QSizeF(headingWidth, headerRect.height())),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       TextHelper::elidedText(heading, _painter->font(), headingWidth));

    if (!folder->description().isEmpty()) {
        _painter->setFont(DesignSystem::font().body2());
        _painter->setPen(ColorHelper::transparent(DesignSystem::color().onSurface(), 0.6));
        const QRectF descriptionRect(headerRect.left() + headingWidth + margin, headerRect.top(),
                                     headerRect.width() - headingWidth - margin,
                                     headerRect.height());
        if (descriptionRect.width() > 0) {
            _painter->drawText(descriptionRect, Qt::AlignLeft | Qt::AlignVCenter,
                               TextHelper::elidedText(folder->description().simplified(),
                                                      _painter->font(), descriptionRect.width()));
        }
    }
}

void GriffonCardItem::paintInsertionState(QPainter* _painter, const QRectF& _rect)
{
    const auto state = insertionState();
    if (state == InsertionState::Empty) {
        return;
    }

    _painter->setPen(Qt::NoPen);
    _painter->setBrush(DesignSystem::color().accent());
    const qreal width = DesignSystem::layout().px4();
    switch (state) {
    case InsertionState::InsertBefore: {
        _painter->drawRoundedRect(QRectF(_rect.left() - width * 2, _rect.top(), width,
                                         _rect.height()),
                                  width / 2, width / 2);
        break;
    }
    case InsertionState::InsertAfter: {
        _painter->drawRoundedRect(QRectF(_rect.right() + width, _rect.top(), width,
                                         _rect.height()),
                                  width / 2, width / 2);
        break;
    }
    case InsertionState::InsertInside: {
        _painter->setPen(QPen(DesignSystem::color().accent(), width));
        _painter->setBrush(Qt::NoBrush);
        _painter->drawRoundedRect(_rect, DesignSystem::card().borderRadius(),
                                  DesignSystem::card().borderRadius());
        break;
    }
    default: {
        break;
    }
    }
}

} // namespace Ui
