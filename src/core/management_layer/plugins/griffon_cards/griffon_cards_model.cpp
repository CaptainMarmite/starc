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
/**
 * @brief Chemin d'un élément depuis la racine (numéros de ligne successifs)
 */
QVector<int> pathOf(TextModelItem* _item)
{
    QVector<int> path;
    for (auto item = _item; item != nullptr && item->parent() != nullptr; item = item->parent()) {
        path.prepend(item->parent()->rowOfChild(item));
    }
    return path;
}

TextModelItem* itemAtPath(TextModelItem* _root, const QVector<int>& _path)
{
    auto item = _root;
    for (const auto row : _path) {
        if (item == nullptr || row < 0 || row >= item->childCount()) {
            return nullptr;
        }
        item = item->childAt(row);
    }
    return item;
}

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

    /**
     * @brief Historique des déplacements faits depuis les cartes, pour les annuler par un
     *        déplacement inverse (voir undoLastMove)
     */
    struct MoveRecord {
        QVector<int> itemPath;
        QVector<int> parentPath;
        int afterRow = -1;
        QByteArray contentHashAfter;
    };
    QVector<MoveRecord> moves;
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
    d->moves.clear();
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
    return moveItemImpl(_item, _afterSibling, _parent, false);
}

bool GriffonCardsModel::undoLastMove()
{
    if (d->textModel.isNull() || d->moves.isEmpty()) {
        return false;
    }

    //
    // On n'annule par déplacement inverse que si le texte n'a pas changé depuis le dernier
    // déplacement (sinon les chemins mémorisés ne sont plus fiables) : dans ce cas on laisse la
    // main à l'annulation standard
    //
    const auto record = d->moves.takeLast();
    if (d->textModel->contentHash() != record.contentHashAfter) {
        d->moves.clear();
        return false;
    }

    auto rootItem = d->textModel->itemForIndex({});
    auto item = itemAtPath(rootItem, record.itemPath);
    auto parent = itemAtPath(rootItem, record.parentPath);
    auto afterSibling = record.afterRow >= 0 && parent != nullptr && record.afterRow < parent->childCount()
        ? parent->childAt(record.afterRow)
        : nullptr;
    if (item == nullptr || parent == nullptr || (record.afterRow >= 0 && afterSibling == nullptr)) {
        d->moves.clear();
        return false;
    }

    const auto isUndone = moveItemImpl(item, afterSibling, parent, true);
    if (isUndone) {
        scheduleRefresh();
    } else {
        d->moves.clear();
    }
    return isUndone;
}

bool GriffonCardsModel::moveItemImpl(TextModelItem* _item, TextModelItem* _afterSibling,
                                     TextModelItem* _parent, bool _isUndo)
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
    //
    // NB : pour une annulation on revient à la position d'origine exacte, sans correction
    //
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
    if (!_isUndo && _afterSibling == nullptr && header != nullptr) {
        _afterSibling = header;
    }
    if (!_isUndo && _afterSibling != nullptr && _afterSibling == footer) {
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
    for (auto next = _isUndo ? nullptr : nextSiblingOf(_afterSibling);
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
    const auto originalParent = _item->parent();
    const int originalRow = originalParent->rowOfChild(_item);
    const auto originalAfterSibling = originalRow > 0 ? originalParent->childAt(originalRow - 1)
                                                      : nullptr;
    d->textModel->saveChanges();
    d->textModel->moveItem(_item, _afterSibling, _parent);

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
        //
        // Retour en arrière : d'abord par le déplacement inverse (les éléments n'ont pas été
        // recréés), et seulement si ça ne suffit pas par l'annulation standard
        //
        if (_item->parent() != nullptr) {
            d->textModel->moveItem(_item, originalAfterSibling, originalParent);
        }
        QVector<QByteArray> paragraphsReverted;
        collectParagraphs(d->textModel->itemForIndex({}), paragraphsReverted);
        std::sort(paragraphsReverted.begin(), paragraphsReverted.end());
        if (hashOf(paragraphsReverted) != documentFingerprintBefore) {
            d->textModel->saveChanges();
            d->textModel->undo();
        }
        d->textModel->saveChanges();
        d->moves.clear();
        return reject(QCoreApplication::translate(
            "GriffonCards", "The move was cancelled to protect your text."));
    }
    d->textModel->saveChanges();

    //
    // 6. Mémoriser de quoi annuler ce déplacement par un déplacement inverse
    //
    if (!_isUndo) {
        Implementation::MoveRecord record;
        record.itemPath = pathOf(_item);
        record.parentPath = pathOf(originalParent);
        record.afterRow = originalAfterSibling != nullptr
            ? originalParent->rowOfChild(originalAfterSibling)
            : -1;
        record.contentHashAfter = d->textModel->contentHash();
        d->moves.append(record);
        constexpr int kMaxMoves = 100;
        if (d->moves.size() > kMaxMoves) {
            d->moves.removeFirst();
        }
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
