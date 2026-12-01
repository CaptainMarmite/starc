#include "griffon_cards_model.h"

#include <business_layer/model/screenplay/text/screenplay_text_model.h>
#include <business_layer/model/text/text_model_folder_item.h>
#include <business_layer/model/text/text_model_group_item.h>
#include <business_layer/model/text/text_model_text_item.h>
#include <business_layer/templates/text_template.h>
#include <utils/logging.h>

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QScopedValueRollback>

#include <algorithm>
#include <functional>


namespace BusinessLayer {

namespace {

/**
 * @brief Peut-on représenter et déplacer cet élément sous forme de carte ?
 */
bool isMovableCardItem(TextModelItem* _item)
{
    if (_item == nullptr || _item->parent() == nullptr) {
        return false;
    }

    if (_item->type() == TextModelItemType::Folder) {
        return true;
    }

    if (_item->type() == TextModelItemType::Group) {
        return static_cast<TextModelGroupItem*>(_item)->groupType() == TextGroupType::Scene;
    }

    return false;
}

/**
 * @brief Élément qui n'a pas de carte (paragraphe, séparateur) : on ne doit jamais insérer une
 *        carte juste avant lui, sinon il se retrouverait visuellement rattaché à cette carte
 */
bool isNonCardSibling(TextModelItem* _item)
{
    return _item != nullptr
        && (_item->type() == TextModelItemType::Text
            || _item->type() == TextModelItemType::Splitter);
}

/**
 * @brief Est-ce que _item est _ancestor ou un de ses descendants
 */
bool isSameOrDescendantOf(TextModelItem* _item, TextModelItem* _ancestor)
{
    for (auto item = _item; item != nullptr; item = item->parent()) {
        if (item == _ancestor) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Collecter les paragraphes « réels » (hors blocs de correction générés automatiquement)
 */
void collectParagraphs(TextModelItem* _item, QVector<QByteArray>& _paragraphs)
{
    if (_item == nullptr) {
        return;
    }

    if (_item->type() == TextModelItemType::Text) {
        const auto textItem = static_cast<TextModelTextItem*>(_item);
        if (textItem->isCorrection() || textItem->isCorrectionContinued()) {
            return;
        }
        QByteArray paragraph = QByteArray::number(static_cast<int>(textItem->paragraphType()));
        paragraph += '\x1f';
        paragraph += textItem->text().toUtf8();
        _paragraphs.append(paragraph);
        return;
    }

    for (int row = 0; row < _item->childCount(); ++row) {
        collectParagraphs(_item->childAt(row), _paragraphs);
    }
}

QByteArray hashOf(const QVector<QByteArray>& _paragraphs)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const auto& paragraph : _paragraphs) {
        hash.addData(paragraph);
        hash.addData(QByteArrayView("\x1e", 1));
    }
    return hash.result();
}

/**
 * @brief Empreinte ordonnée d'un sous-arbre : le contenu de la carte déplacée doit rester
 *        strictement identique, dans le même ordre
 */
QByteArray orderedFingerprint(TextModelItem* _item)
{
    QVector<QByteArray> paragraphs;
    collectParagraphs(_item, paragraphs);
    return hashOf(paragraphs);
}

} // namespace


class GriffonCardsModel::Implementation
{
public:
    QPointer<ScreenplayTextModel> textModel;

    /**
     * @brief Protection contre la réentrance (le moteur de cartes peut réagir aux signaux du
     *        modèle pendant le déplacement)
     */
    bool isMoving = false;
};


// ****


GriffonCardsModel::GriffonCardsModel(QObject* _parent)
    : QIdentityProxyModel(_parent)
    , d(new Implementation)
{
}

GriffonCardsModel::~GriffonCardsModel() = default;

ScreenplayTextModel* GriffonCardsModel::textModel() const
{
    return d->textModel;
}

void GriffonCardsModel::setTextModel(ScreenplayTextModel* _model)
{
    if (d->textModel == _model) {
        return;
    }

    d->textModel = _model;
    setSourceModel(_model);
}

TextModelItem* GriffonCardsModel::itemForIndex(const QModelIndex& _index) const
{
    if (d->textModel.isNull()) {
        return nullptr;
    }

    if (_index.isValid() && _index.model() == this) {
        return d->textModel->itemForIndex(mapToSource(_index));
    }
    return d->textModel->itemForIndex(_index);
}

QModelIndex GriffonCardsModel::indexForItem(TextModelItem* _item) const
{
    if (d->textModel.isNull() || _item == nullptr) {
        return {};
    }

    return mapFromSource(d->textModel->indexForItem(_item));
}

bool GriffonCardsModel::moveRows(const QModelIndex& _sourceParent, int _sourceRow, int _count,
                                 const QModelIndex& _destinationParent, int _destinationRow)
{
    if (d->textModel.isNull() || _count != 1) {
        return false;
    }

    auto item = itemForIndex(index(_sourceRow, 0, _sourceParent));
    auto parentItem = itemForIndex(_destinationParent);
    if (item == nullptr || parentItem == nullptr) {
        return false;
    }

    //
    // Même convention que TextModel::moveRows : on insère après l'élément situé à
    // _destinationRow - 1 (numérotation avant déplacement)
    //
    TextModelItem* afterSibling = nullptr;
    if (_destinationRow > 0) {
        afterSibling = parentItem->childAt(std::min(_destinationRow, parentItem->childCount()) - 1);
    }

    //
    // Le moteur de cartes a déjà rattaché la carte à son nouveau conteneur à l'écran ; si au final
    // rien n'a bougé dans le texte (position corrigée identique, ou refus), on recharge les cartes
    // pour que l'écran reflète exactement le modèle
    //
    auto positionOf = [](TextModelItem* _item) {
        const auto parent = _item->parent();
        const int row = parent != nullptr ? parent->rowOfChild(_item) : -1;
        return qMakePair(parent, row > 0 ? parent->childAt(row - 1) : nullptr);
    };
    const auto positionBefore = positionOf(item);
    const auto isMoved = moveItemSafely(item, afterSibling, parentItem);
    //
    // NB : en cas de refus après annulation, le modèle a pu recréer ses éléments, on ne touche
    //      donc plus à item
    //
    if (!isMoved || positionOf(item) == positionBefore) {
        scheduleRefresh();
    }
    return isMoved;
}

void GriffonCardsModel::scheduleRefresh()
{
    QMetaObject::invokeMethod(
        this,
        [this] {
            beginResetModel();
            endResetModel();
        },
        Qt::QueuedConnection);
}

bool GriffonCardsModel::moveItemSafely(TextModelItem* _item, TextModelItem* _afterSibling,
                                       TextModelItem* _parent)
{
    auto reject = [this](const QString& _reason) {
        Log::warning("[GriffonCards] Move rejected: %1", _reason);
        emit moveRejected(_reason);
        return false;
    };

    if (d->isMoving || d->textModel.isNull()) {
        return false;
    }

    //
    // 1. Validation
    //
    if (!isMovableCardItem(_item)) {
        return reject(QCoreApplication::translate("GriffonCards", "This element can't be moved."));
    }

    auto rootItem = d->textModel->itemForIndex({});
    if (_parent == nullptr) {
        _parent = _afterSibling != nullptr ? _afterSibling->parent() : rootItem;
    }
    if (_parent == nullptr || _parent->type() != TextModelItemType::Folder) {
        return reject(QCoreApplication::translate(
            "GriffonCards", "A card can only be placed in the screenplay, an act or a sequence."));
    }
    if (isSameOrDescendantOf(_parent, _item)) {
        return reject(
            QCoreApplication::translate("GriffonCards", "A folder can't be moved inside itself."));
    }
    if (_afterSibling == _item) {
        return true;
    }
    if (_afterSibling != nullptr && _afterSibling->parent() != _parent) {
        return reject(QCoreApplication::translate("GriffonCards", "Invalid drop position."));
    }

    //
    // 2. Correction de la position d'insertion
    //
    // ... dans un acte / une séquence, la première ligne est l'en-tête et la dernière le pied :
    //     on reste toujours entre les deux
    //
    const bool isRootParent = _parent == rootItem;
    TextModelItem* header = nullptr;
    TextModelItem* footer = nullptr;
    if (!isRootParent && _parent->childCount() > 0) {
        if (isNonCardSibling(_parent->childAt(0))) {
            header = _parent->childAt(0);
        }
        if (_parent->childCount() > 1 && isNonCardSibling(_parent->childAt(_parent->childCount() - 1))) {
            footer = _parent->childAt(_parent->childCount() - 1);
        }
    }
    if (_afterSibling == nullptr && header != nullptr) {
        _afterSibling = header;
    }
    if (_afterSibling != nullptr && _afterSibling == footer) {
        //
        // ... on se place juste avant le pied
        //
        const int footerRow = _parent->rowOfChild(footer);
        _afterSibling = footerRow > 0 ? _parent->childAt(footerRow - 1) : header;
        if (_afterSibling == _item) {
            return true;
        }
    }
    //
    // ... ne jamais s'insérer devant du texte qui n'appartient à aucune scène : on avance
    //     jusqu'à la prochaine carte (ou jusqu'au pied du dossier)
    //
    auto nextSiblingOf = [_parent, _item](TextModelItem* _sibling) -> TextModelItem* {
        int row = _sibling == nullptr ? 0 : _parent->rowOfChild(_sibling) + 1;
        for (; row < _parent->childCount(); ++row) {
            auto candidate = _parent->childAt(row);
            if (candidate != _item) {
                return candidate;
            }
        }
        return nullptr;
    };
    for (auto next = nextSiblingOf(_afterSibling);
         next != nullptr && next != footer && isNonCardSibling(next);
         next = nextSiblingOf(_afterSibling)) {
        _afterSibling = next;
    }
    //
    // ... si au final l'élément ne bouge pas, rien à faire
    //
    if (_item->parent() == _parent) {
        const int itemRow = _parent->rowOfChild(_item);
        const auto previous = itemRow > 0 ? _parent->childAt(itemRow - 1) : nullptr;
        if (previous == _afterSibling) {
            return true;
        }
    }

    //
    // 3. Empreintes avant déplacement
    //
    QVector<QByteArray> paragraphsBefore;
    collectParagraphs(rootItem, paragraphsBefore);
    std::sort(paragraphsBefore.begin(), paragraphsBefore.end());
    const auto documentFingerprintBefore = hashOf(paragraphsBefore);
    const auto itemFingerprintBefore = orderedFingerprint(_item);

    //
    // 4. Déplacement isolé dans sa propre étape d'annulation
    //
    QScopedValueRollback<bool> movingGuard(d->isMoving, true);
    d->textModel->saveChanges();
    d->textModel->moveItem(_item, _afterSibling, _parent);
    d->textModel->saveChanges();

    //
    // 5. Vérification : le moindre écart et on revient en arrière
    //
    QVector<QByteArray> paragraphsAfter;
    collectParagraphs(d->textModel->itemForIndex({}), paragraphsAfter);
    std::sort(paragraphsAfter.begin(), paragraphsAfter.end());
    const bool isDocumentIntact = hashOf(paragraphsAfter) == documentFingerprintBefore;
    const bool isItemIntact = _item->parent() == _parent
        && orderedFingerprint(_item) == itemFingerprintBefore;
    if (!isDocumentIntact || !isItemIntact) {
        Log::critical("[GriffonCards] Integrity check failed after move (document=%1, card=%2), "
                      "reverting",
                      isDocumentIntact ? QStringLiteral("ok") : QStringLiteral("changed"),
                      isItemIntact ? QStringLiteral("ok") : QStringLiteral("changed"));
        d->textModel->undo();
        return reject(QCoreApplication::translate(
            "GriffonCards", "The move was cancelled to protect your text."));
    }

    return true;
}

QByteArray GriffonCardsModel::contentFingerprint(TextModelItem* _root)
{
    QVector<QByteArray> paragraphs;
    collectParagraphs(_root, paragraphs);
    std::sort(paragraphs.begin(), paragraphs.end());
    return hashOf(paragraphs);
}

} // namespace BusinessLayer
