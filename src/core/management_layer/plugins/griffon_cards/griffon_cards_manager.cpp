#include "griffon_cards_manager.h"

#include "griffon_cards_view.h"

#include <business_layer/model/screenplay/text/screenplay_text_model.h>

#include <QPointer>


namespace ManagementLayer {

class GriffonCardsManager::Implementation
{
public:
    explicit Implementation(GriffonCardsManager* _q);

    Ui::GriffonCardsView* createView(BusinessLayer::AbstractModel* _model);
    void setModelForView(BusinessLayer::AbstractModel* _model, Ui::GriffonCardsView* _view);

    GriffonCardsManager* q = nullptr;

    QPointer<Ui::GriffonCardsView> view;
    QPointer<Ui::GriffonCardsView> secondaryView;

    struct ViewAndModel {
        QPointer<Ui::GriffonCardsView> view;
        QPointer<BusinessLayer::ScreenplayTextModel> model;
    };
    QVector<ViewAndModel> allViews;
};

GriffonCardsManager::Implementation::Implementation(GriffonCardsManager* _q)
    : q(_q)
{
}

Ui::GriffonCardsView* GriffonCardsManager::Implementation::createView(
    BusinessLayer::AbstractModel* _model)
{
    auto view = new Ui::GriffonCardsView;
    view->loadViewSettings();
    setModelForView(_model, view);
    return view;
}

void GriffonCardsManager::Implementation::setModelForView(BusinessLayer::AbstractModel* _model,
                                                         Ui::GriffonCardsView* _view)
{
    auto model = qobject_cast<BusinessLayer::ScreenplayTextModel*>(_model);

    for (auto& viewAndModel : allViews) {
        if (viewAndModel.view == _view) {
            if (viewAndModel.model == model) {
                return;
            }
            _view->saveViewSettings();
            viewAndModel.model = model;
            _view->setModel(model);
            return;
        }
    }

    allViews.append({ _view, model });
    _view->setModel(model);
}


// ****


GriffonCardsManager::GriffonCardsManager(QObject* _parent)
    : QObject(_parent)
    , d(new Implementation(this))
{
}

GriffonCardsManager::~GriffonCardsManager() = default;

QObject* GriffonCardsManager::asQObject()
{
    return this;
}

Ui::IDocumentView* GriffonCardsManager::view()
{
    return d->view;
}

Ui::IDocumentView* GriffonCardsManager::view(BusinessLayer::AbstractModel* _model)
{
    if (d->view.isNull()) {
        d->view = d->createView(_model);

        //
        // Seule la vue principale dialogue avec le navigateur du document
        //
        connect(d->view, &Ui::GriffonCardsView::currentModelIndexChanged, this,
                &GriffonCardsManager::currentModelIndexChanged);
    } else {
        d->setModelForView(_model, d->view);
    }
    return d->view;
}

Ui::IDocumentView* GriffonCardsManager::secondaryView()
{
    return d->secondaryView;
}

Ui::IDocumentView* GriffonCardsManager::secondaryView(BusinessLayer::AbstractModel* _model)
{
    if (d->secondaryView.isNull()) {
        d->secondaryView = d->createView(_model);
    } else {
        d->setModelForView(_model, d->secondaryView);
    }
    return d->secondaryView;
}

Ui::IDocumentView* GriffonCardsManager::createView(BusinessLayer::AbstractModel* _model)
{
    return d->createView(_model);
}

void GriffonCardsManager::resetModels()
{
    for (auto& viewAndModel : d->allViews) {
        if (viewAndModel.view.isNull()) {
            continue;
        }
        d->setModelForView(nullptr, viewAndModel.view);
    }
}

void GriffonCardsManager::reconfigure(const QStringList& _changedSettingsKeys)
{
    for (const auto& viewAndModel : std::as_const(d->allViews)) {
        if (!viewAndModel.view.isNull()) {
            viewAndModel.view->reconfigure(_changedSettingsKeys);
        }
    }
}

void GriffonCardsManager::bind(IDocumentManager* _manager)
{
    if (d->view.isNull() || _manager == nullptr || _manager->asQObject() == nullptr) {
        return;
    }

    const auto isConnectedFirstTime
        = connect(_manager->asQObject(), SIGNAL(currentModelIndexChanged(QModelIndex)), this,
                  SLOT(setCurrentModelIndex(QModelIndex)), Qt::UniqueConnection);

    //
    // Au premier branchement, on signale la carte courante pour que le navigateur la montre
    //
    if (isConnectedFirstTime) {
        QMetaObject::invokeMethod(
            this,
            [this] {
                if (!d->view.isNull()) {
                    emit currentModelIndexChanged(d->view->currentModelIndex());
                }
            },
            Qt::QueuedConnection);
    }
}

void GriffonCardsManager::saveSettings()
{
    for (auto& viewAndModel : d->allViews) {
        if (!viewAndModel.view.isNull()) {
            viewAndModel.view->saveViewSettings();
        }
    }
}

void GriffonCardsManager::setEditingMode(DocumentEditingMode _mode)
{
    for (auto& viewAndModel : d->allViews) {
        if (!viewAndModel.view.isNull()) {
            viewAndModel.view->setEditingMode(_mode);
        }
    }
}

void GriffonCardsManager::setCurrentModelIndex(const QModelIndex& _index)
{
    if (!_index.isValid() || d->view.isNull()) {
        return;
    }

    QSignalBlocker blocker(this);
    d->view->setCurrentModelIndex(_index);
}

} // namespace ManagementLayer
