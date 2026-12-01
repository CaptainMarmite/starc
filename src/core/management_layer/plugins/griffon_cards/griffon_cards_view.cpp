#include "griffon_cards_view.h"

#include "griffon_cards_graphics_view.h"
#include "griffon_cards_model.h"

#include <business_layer/model/screenplay/screenplay_dictionaries_model.h>
#include <business_layer/model/screenplay/text/screenplay_text_model.h>
#include <business_layer/model/screenplay/text/screenplay_text_model_scene_item.h>
#include <business_layer/model/text/text_model_folder_item.h>
#include <business_layer/model/text/text_model_group_item.h>
#include <business_layer/model/text/text_model_text_item.h>
#include <business_layer/templates/text_template.h>
#include <data_layer/storage/settings_storage.h>
#include <data_layer/storage/storage_facade.h>
#include <interfaces/management_layer/i_document_manager.h>
#include <ui/design_system/design_system.h>
#include <ui/modules/cards/card_item_parameters_view.h>
#include <ui/widgets/floating_tool_bar/floating_tool_bar.h>
#include <ui/widgets/splitter/splitter.h>

#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QPointer>
#include <QScopedValueRollback>
#include <QToolTip>
#include <QVBoxLayout>


namespace Ui {

namespace {
const QString kSettingsKey = QStringLiteral("griffon-cards");
const QString kCardsStateKey = kSettingsKey + "/cards-state";
const QString kSidebarStateKey = kSettingsKey + "/sidebar-state";
const QString kIsParametersVisibleKey = kSettingsKey + "/is-parameters-visible";
const QString kCardsSizeKey = kSettingsKey + "/cards-size";
} // namespace

class GriffonCardsView::Implementation
{
public:
    explicit Implementation(GriffonCardsView* _q);

    /**
     * @brief Élément du modèle de texte de la carte sélectionnée
     */
    BusinessLayer::TextModelItem* currentItem() const;

    /**
     * @brief Afficher les paramètres de l'élément dans le panneau latéral
     */
    void showParametersFor(BusinessLayer::TextModelItem* _item);

    /**
     * @brief Afficher / masquer le panneau des paramètres
     */
    void setParametersVisible(bool _visible);

    /**
     * @brief Ajouter une nouvelle scène après la carte sélectionnée
     */
    void addScene();

    /**
     * @brief Positionner la barre d'outils flottante
     */
    void updateToolbarGeometry();


    GriffonCardsView* q = nullptr;

    QPointer<BusinessLayer::ScreenplayTextModel> model;
    BusinessLayer::GriffonCardsModel* cardsModel = nullptr;

    GriffonCardsGraphicsView* cardsView = nullptr;
    CardItemParametersView* itemParametersView = nullptr;
    Splitter* splitter = nullptr;
    FloatingToolBar* toolbar = nullptr;
    QAction* addSceneAction = nullptr;
    QAction* showParametersAction = nullptr;
    QAction* zoomInAction = nullptr;
    QAction* zoomOutAction = nullptr;

    bool isReadOnly = false;
    /**
     * @brief Garde-fou contre les boucles de sélection carte <-> navigateur
     */
    bool isSelectionSyncInProgress = false;
};

GriffonCardsView::Implementation::Implementation(GriffonCardsView* _q)
    : q(_q)
    , cardsModel(new BusinessLayer::GriffonCardsModel(_q))
    , cardsView(new GriffonCardsGraphicsView(_q))
    , itemParametersView(new CardItemParametersView(_q))
    , splitter(new Splitter(_q))
    , toolbar(new FloatingToolBar(cardsView))
    , addSceneAction(new QAction(_q))
    , showParametersAction(new QAction(_q))
    , zoomInAction(new QAction(_q))
    , zoomOutAction(new QAction(_q))
{
    cardsView->setCardsViewType(CardsGraphicsViewType::Rows);
    cardsView->setCardsRatio(3);
    cardsView->setCardsSpacing(0);
    cardsView->setCardsInRow(-1);
    cardsView->setModel(cardsModel);

    itemParametersView->setStartDateTimeVisible(false);
    itemParametersView->setStampVisible(false);
    itemParametersView->hide();

    addSceneAction->setIconText(u8"\U000F0415"); // plus
    showParametersAction->setIconText(u8"\U000F1A7D");
    showParametersAction->setCheckable(true);
    zoomOutAction->setIconText(u8"\U000F06EC"); // magnify-minus-outline
    zoomInAction->setIconText(u8"\U000F06ED"); // magnify-plus-outline
    toolbar->addAction(addSceneAction);
    toolbar->addAction(zoomOutAction);
    toolbar->addAction(zoomInAction);
    toolbar->addAction(showParametersAction);
}

BusinessLayer::TextModelItem* GriffonCardsView::Implementation::currentItem() const
{
    const auto index = cardsView->selectedCardItemIndex();
    if (!index.isValid()) {
        return nullptr;
    }
    return cardsModel->itemForIndex(index);
}

void GriffonCardsView::Implementation::showParametersFor(BusinessLayer::TextModelItem* _item)
{
    using namespace BusinessLayer;

    if (_item == nullptr || model.isNull()
        || (_item->type() != TextModelItemType::Folder
            && _item->type() != TextModelItemType::Group)) {
        return;
    }

    //
    // Pendant le remplissage, on bloque les signaux du panneau pour ne rien réécrire dans le
    // modèle
    //
    QSignalBlocker signalBlocker(itemParametersView);

    if (_item->type() == TextModelItemType::Folder) {
        itemParametersView->setItemType(CardItemType::Folder);

        const auto folderItem = static_cast<TextModelFolderItem*>(_item);
        itemParametersView->setColor(folderItem->color());
        itemParametersView->setTitle(folderItem->heading());
        itemParametersView->setDescription(folderItem->description());
        itemParametersView->setStamp(folderItem->stamp());
        return;
    }

    const auto groupItem = static_cast<TextModelGroupItem*>(_item);
    if (groupItem->groupType() != TextGroupType::Scene) {
        return;
    }

    itemParametersView->setItemType(CardItemType::Scene);

    const auto sceneItem = static_cast<ScreenplayTextModelSceneItem*>(groupItem);
    itemParametersView->setColor(sceneItem->color());
    itemParametersView->setTitle(sceneItem->title());
    itemParametersView->setHeading(sceneItem->heading());
    itemParametersView->setBeats(sceneItem->beats());
    itemParametersView->setStoryDay(sceneItem->storyDay(), model->dictionariesModel()->storyDays());
    itemParametersView->setStamp(sceneItem->stamp());
    if (const auto sceneNumber = sceneItem->number(); sceneNumber.has_value()) {
        itemParametersView->setNumber(sceneNumber->followNumber + sceneNumber->value,
                                      sceneNumber->isCustom, sceneNumber->isEatNumber,
                                      sceneNumber->isLocked);
    } else {
        itemParametersView->setNumber({}, false, true, false);
    }
    itemParametersView->setTags(sceneItem->tags(), model->dictionariesModel()->tags());
}

void GriffonCardsView::Implementation::setParametersVisible(bool _visible)
{
    QSignalBlocker blocker(showParametersAction);
    showParametersAction->setChecked(_visible);

    itemParametersView->setVisible(_visible);
    if (_visible) {
        showParametersFor(currentItem());
        if (splitter->sizes().constLast() == 0) {
            const auto sideBarWidth = itemParametersView->sizeHint().width();
            splitter->setSizes({ q->width() - sideBarWidth, sideBarWidth });
        }
    } else {
        splitter->setSizes({ 1, 0 });
    }
}

void GriffonCardsView::Implementation::addScene()
{
    using namespace BusinessLayer;

    if (model.isNull() || isReadOnly) {
        return;
    }

    auto rootItem = model->itemForIndex({});

    //
    // Où insérer : après la scène sélectionnée, ou à la fin de l'acte / séquence sélectionné,
    // ou à la fin du scénario
    //
    TextModelItem* afterItem = nullptr;
    TextModelItem* parentItem = rootItem;
    if (auto selected = currentItem(); selected != nullptr) {
        if (selected->type() == TextModelItemType::Group) {
            afterItem = selected;
            parentItem = selected->parent();
        } else if (selected->type() == TextModelItemType::Folder && selected->childCount() >= 2) {
            parentItem = selected;
            afterItem = selected->childAt(selected->childCount() - 2); // juste avant le pied
        }
    }

    auto sceneHeading = model->createTextItem();
    sceneHeading->setParagraphType(TextParagraphType::SceneHeading);
    auto sceneItem = model->createGroupItem(TextGroupType::Scene);
    sceneItem->appendItems({ sceneHeading });

    //
    // Ajout isolé dans sa propre étape d'annulation
    //
    model->saveChanges();
    if (afterItem != nullptr) {
        model->insertItem(sceneItem, afterItem);
    } else {
        model->appendItem(sceneItem, parentItem);
    }
    model->saveChanges();

    //
    // Sélectionner la nouvelle carte et ouvrir ses paramètres pour la remplir
    //
    cardsView->selectCardItemIndex(cardsModel->indexForItem(sceneItem));
    setParametersVisible(true);
}

void GriffonCardsView::Implementation::updateToolbarGeometry()
{
    toolbar->resize(toolbar->sizeHint());
    toolbar->move(QPointF(DesignSystem::layout().px24(), DesignSystem::layout().px24()).toPoint());
    toolbar->raise();
}


// ****


GriffonCardsView::GriffonCardsView(QWidget* _parent)
    : Widget(_parent)
    , d(new Implementation(this))
{
    d->splitter->setWidgets(d->cardsView, d->itemParametersView);
    d->splitter->setSizes({ 1, 0 });
    d->splitter->setHidePanelButtonAvailable(true, false);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    layout->addWidget(d->splitter);

    //
    // Sélection d'une carte -> paramètres + navigateur
    //
    connect(d->cardsView, &CardsGraphicsView::itemSelected, this, [this](const QModelIndex& _index) {
        d->showParametersFor(d->cardsModel->itemForIndex(_index));
        if (!d->isSelectionSyncInProgress) {
            emit currentModelIndexChanged(d->cardsModel->mapToSource(_index));
        }
    });
    connect(d->cardsView, &CardsGraphicsView::itemDoubleClicked, this, [this] {
        d->setParametersVisible(true);
    });
    connect(d->cardsView, &CardsGraphicsView::undoPressed, this, [this] {
        if (d->model.isNull() || d->isReadOnly) {
            return;
        }
        //
        // Les déplacements de cartes s'annulent par un déplacement inverse (rapide et sûr) ;
        // tout le reste passe par l'annulation standard
        //
        if (!d->cardsModel->undoLastMove()) {
            d->model->undo();
        }
    });
    connect(d->cardsView, &CardsGraphicsView::redoPressed, this, [this] {
        if (!d->model.isNull() && !d->isReadOnly) {
            d->model->redo();
        }
    });
    connect(d->cardsModel, &BusinessLayer::GriffonCardsModel::moveRejected, this,
            [this](const QString& _reason) {
                QToolTip::showText(QCursor::pos(), _reason, d->cardsView);
            });

    //
    // Barre d'outils
    //
    connect(d->addSceneAction, &QAction::triggered, this, [this] { d->addScene(); });
    connect(d->showParametersAction, &QAction::toggled, this,
            [this](bool _checked) { d->setParametersVisible(_checked); });
    connect(d->zoomInAction, &QAction::triggered, d->cardsView, &CardsGraphicsView::zoomIn);
    connect(d->zoomOutAction, &QAction::triggered, d->cardsView, &CardsGraphicsView::zoomOut);

    //
    // Édition depuis le panneau des paramètres (même logique que le traitement de STARC)
    //
    using namespace BusinessLayer;
    connect(d->itemParametersView, &CardItemParametersView::colorChanged, this,
            [this](const QColor& _color) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()) {
                    return;
                }
                if (item->type() == TextModelItemType::Folder) {
                    static_cast<TextModelFolderItem*>(item)->setColor(_color);
                } else if (item->type() == TextModelItemType::Group) {
                    static_cast<TextModelGroupItem*>(item)->setColor(_color);
                } else {
                    return;
                }
                d->model->updateItem(item);
            });
    connect(d->itemParametersView, &CardItemParametersView::titleChanged, this,
            [this](const QString& _title) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()) {
                    return;
                }
                if (item->type() == TextModelItemType::Folder) {
                    //
                    // Le titre d'un dossier est son paragraphe d'en-tête
                    //
                    if (item->childCount() == 0
                        || item->childAt(0)->type() != TextModelItemType::Text) {
                        return;
                    }
                    auto textItem = static_cast<TextModelTextItem*>(item->childAt(0));
                    textItem->setText(_title);
                    d->model->updateItem(textItem);
                } else if (item->type() == TextModelItemType::Group) {
                    static_cast<TextModelGroupItem*>(item)->setTitle(_title);
                    d->model->updateItem(item);
                }
            });
    connect(d->itemParametersView, &CardItemParametersView::headingChanged, this,
            [this](const QString& _heading) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group || item->childCount() == 0
                    || item->childAt(0)->type() != TextModelItemType::Text) {
                    return;
                }
                auto textItem = static_cast<TextModelTextItem*>(item->childAt(0));
                textItem->setText(_heading);
                d->model->updateItem(textItem);
            });
    connect(d->itemParametersView, &CardItemParametersView::descriptionChanged, this,
            [this](const QString& _description) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Folder) {
                    return;
                }
                auto folderItem = static_cast<TextModelFolderItem*>(item);
                folderItem->setDescription(_description);
                d->model->updateItem(folderItem);
            });
    //
    // Résumé de la scène = ses beats
    //
    auto findBeat = [](TextModelItem* _scene, int _beatIndex) -> TextModelItem* {
        int currentBeatIndex = 0;
        for (int childIndex = 1; childIndex < _scene->childCount(); ++childIndex) {
            auto child = _scene->childAt(childIndex);
            if (child->type() != TextModelItemType::Group) {
                continue;
            }
            if (currentBeatIndex == _beatIndex) {
                return child;
            }
            ++currentBeatIndex;
        }
        return nullptr;
    };
    connect(d->itemParametersView, &CardItemParametersView::beatAdded, this,
            [this, findBeat](int _beatIndex) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group) {
                    return;
                }
                auto previousBeat = findBeat(item, _beatIndex - 1);
                if (previousBeat == nullptr) {
                    return;
                }
                auto beatHeadingItem = d->model->createTextItem();
                beatHeadingItem->setParagraphType(TextParagraphType::BeatHeading);
                auto beatItem = d->model->createGroupItem(TextGroupType::Beat);
                beatItem->appendItems({ beatHeadingItem });
                d->model->insertItem(beatItem, previousBeat);
            });
    connect(d->itemParametersView, &CardItemParametersView::beatChanged, this,
            [this, findBeat](int _beatIndex, const QString& _beat) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group) {
                    return;
                }
                TextModelTextItem* beatHeadingItem = nullptr;
                if (auto beat = findBeat(item, _beatIndex);
                    beat != nullptr && beat->childCount() > 0
                    && beat->childAt(0)->type() == TextModelItemType::Text) {
                    beatHeadingItem = static_cast<TextModelTextItem*>(beat->childAt(0));
                }
                //
                // Aucun beat encore : on crée le premier à la fin de la scène
                //
                if (beatHeadingItem == nullptr) {
                    beatHeadingItem = d->model->createTextItem();
                    beatHeadingItem->setParagraphType(TextParagraphType::BeatHeading);
                    auto beatItem = d->model->createGroupItem(TextGroupType::Beat);
                    beatItem->appendItems({ beatHeadingItem });
                    d->model->appendItem(beatItem, item);
                }
                beatHeadingItem->setText(_beat);
                d->model->updateItem(beatHeadingItem);
            });
    connect(d->itemParametersView, &CardItemParametersView::beatRemoved, this,
            [this, findBeat](int _beatIndex) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group) {
                    return;
                }
                auto beatItem = findBeat(item, _beatIndex);
                if (beatItem == nullptr) {
                    return;
                }
                //
                // Le texte écrit sous ce beat n'est JAMAIS supprimé : il est rattaché au beat
                // précédent (ou à la scène), seul l'intitulé du beat disparaît. L'opération est
                // isolée dans sa propre étape d'annulation
                //
                d->model->saveChanges();
                if (beatItem->childCount() > 1) {
                    QVector<TextModelItem*> beatChildren;
                    while (beatItem->childCount() > 1) {
                        auto beatChildItem = beatItem->childAt(1);
                        d->model->takeItem(beatChildItem);
                        beatChildren.append(beatChildItem);
                    }

                    const int beatItemIndex = beatItem->parent()->rowOfChild(beatItem);
                    auto beforeBeatItem = beatItem->parent()->childAt(beatItemIndex - 1);
                    Q_ASSERT(beforeBeatItem);
                    if (beforeBeatItem->type() == TextModelItemType::Group) {
                        d->model->appendItems(beatChildren, beforeBeatItem);
                    } else {
                        d->model->insertItems(beatChildren, beforeBeatItem);
                    }
                }
                d->model->removeItem(beatItem);
                d->model->saveChanges();
            });
    connect(d->itemParametersView, &CardItemParametersView::storyDayChanged, this,
            [this](const QString& _storyDay) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group) {
                    return;
                }
                auto groupItem = static_cast<TextModelGroupItem*>(item);
                d->model->dictionariesModel()->removeStoryDay(groupItem->storyDay());
                d->model->dictionariesModel()->addStoryDay(_storyDay);
                groupItem->setStoryDay(_storyDay);
                d->model->updateItem(groupItem);
            });
    connect(d->itemParametersView, &CardItemParametersView::numberChanged, this,
            [this](const QString& _number, bool _isCustom, bool _isEatNumber) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group) {
                    return;
                }
                auto groupItem = static_cast<TextModelGroupItem*>(item);
                if (_isCustom) {
                    groupItem->setCustomNumber(_number, _isEatNumber);
                } else {
                    groupItem->resetNumber();
                }
                d->model->updateItem(groupItem);
            });
    connect(d->itemParametersView, &CardItemParametersView::tagsChanged, this,
            [this](const QVector<QPair<QString, QColor>>& _tags) {
                auto item = d->currentItem();
                if (item == nullptr || d->model.isNull()
                    || item->type() != TextModelItemType::Group) {
                    return;
                }
                auto groupItem = static_cast<TextModelGroupItem*>(item);
                d->model->dictionariesModel()->removeTags(groupItem->tags());
                d->model->dictionariesModel()->addTags(_tags);
                groupItem->setTags(_tags);
                d->model->updateItem(groupItem);
            });

    updateTranslations();
    designSystemChangeEvent(nullptr);
}

GriffonCardsView::~GriffonCardsView() = default;

QWidget* GriffonCardsView::asQWidget()
{
    return this;
}

void GriffonCardsView::setEditingMode(ManagementLayer::DocumentEditingMode _mode)
{
    d->isReadOnly = _mode != ManagementLayer::DocumentEditingMode::Edit;
    d->cardsView->setReadOnly(d->isReadOnly);
    d->itemParametersView->setReadOnly(d->isReadOnly);
    d->addSceneAction->setEnabled(!d->isReadOnly);
}

void GriffonCardsView::setCurrentModelIndex(const QModelIndex& _index)
{
    if (!_index.isValid() || d->model.isNull() || _index.model() != d->model) {
        return;
    }

    //
    // Remonter jusqu'à la scène / au dossier qui contient l'élément (un paragraphe, un beat...)
    //
    auto item = d->model->itemForIndex(_index);
    while (item != nullptr && item->parent() != nullptr) {
        if (item->type() == BusinessLayer::TextModelItemType::Folder
            || (item->type() == BusinessLayer::TextModelItemType::Group
                && static_cast<BusinessLayer::TextModelGroupItem*>(item)->groupType()
                    == BusinessLayer::TextGroupType::Scene)) {
            break;
        }
        item = item->parent();
    }
    if (item == nullptr || item->parent() == nullptr) {
        return;
    }

    QScopedValueRollback guard(d->isSelectionSyncInProgress, true);
    d->cardsView->selectCardItemIndex(d->cardsModel->indexForItem(item));
}

void GriffonCardsView::reconfigure(const QStringList& _changedSettingsKeys)
{
    Q_UNUSED(_changedSettingsKeys)
    d->cardsView->update();
}

void GriffonCardsView::loadViewSettings()
{
    const auto cardsState = settingsValue(kCardsStateKey);
    if (cardsState.isValid()) {
        d->cardsView->restoreState(cardsState.toByteArray());
    }
    d->cardsView->setCardsSize(settingsValue(kCardsSizeKey, 0).toInt());

    const auto sidebarState = settingsValue(kSidebarStateKey);
    if (sidebarState.isValid()) {
        d->splitter->restoreState(sidebarState.toByteArray());
    }
    d->setParametersVisible(settingsValue(kIsParametersVisibleKey, false).toBool());
}

void GriffonCardsView::saveViewSettings()
{
    setSettingsValue(kCardsStateKey, d->cardsView->saveState());
    setSettingsValue(kSidebarStateKey, d->splitter->saveState());
    setSettingsValue(kIsParametersVisibleKey, d->showParametersAction->isChecked());
}

void GriffonCardsView::setModel(BusinessLayer::ScreenplayTextModel* _model)
{
    if (d->model == _model) {
        return;
    }

    if (!d->model.isNull()) {
        d->model->disconnect(this);
    }

    d->model = _model;
    d->cardsModel->setTextModel(_model);

    if (!d->model.isNull()) {
        //
        // Quand le texte change dans l'éditeur, on rafraîchit le panneau (sauf si l'utilisateur
        // est justement en train d'y écrire)
        //
        connect(d->model, &QAbstractItemModel::dataChanged, this, [this] {
            if (!d->itemParametersView->isVisible()) {
                return;
            }
            const auto focusWidget = QApplication::focusWidget();
            if (focusWidget != nullptr && d->itemParametersView->isAncestorOf(focusWidget)) {
                return;
            }
            d->showParametersFor(d->currentItem());
        });
    }
}

QModelIndex GriffonCardsView::currentModelIndex() const
{
    return d->cardsModel->mapToSource(d->cardsView->selectedCardItemIndex());
}

void GriffonCardsView::resizeEvent(QResizeEvent* _event)
{
    Widget::resizeEvent(_event);
    d->updateToolbarGeometry();
}

void GriffonCardsView::updateTranslations()
{
    d->addSceneAction->setToolTip(tr("Add scene"));
    d->showParametersAction->setToolTip(tr("Show card parameters"));
    d->zoomInAction->setToolTip(tr("Zoom in"));
    d->zoomOutAction->setToolTip(tr("Zoom out"));
}

void GriffonCardsView::designSystemChangeEvent(DesignSystemChangeEvent* _event)
{
    if (_event != nullptr) {
        Widget::designSystemChangeEvent(_event);
    }

    setBackgroundColor(DesignSystem::color().surface());
    d->cardsView->setBackgroundColor(DesignSystem::color().surface());
    d->splitter->setBackgroundColor(DesignSystem::color().surface());
    d->toolbar->setBackgroundColor(DesignSystem::color().background());
    d->toolbar->setTextColor(DesignSystem::color().onBackground());
    d->updateToolbarGeometry();
}

} // namespace Ui
