#include "griffon_ai_manager.h"

#include "griffon_ai_view.h"

#include <QPointer>

namespace ManagementLayer {

class GriffonAiManager::Implementation
{
public:
    Ui::GriffonAiView* createView()
    {
        auto view = new Ui::GriffonAiView;
        views.append(view);
        return view;
    }

    QPointer<Ui::GriffonAiView> mainView;
    QVector<QPointer<Ui::GriffonAiView>> views;
};


// ****


GriffonAiManager::GriffonAiManager(QObject* _parent)
    : QObject(_parent)
    , d(new Implementation)
{
}

GriffonAiManager::~GriffonAiManager() = default;

QObject* GriffonAiManager::asQObject()
{
    return this;
}

Ui::IDocumentView* GriffonAiManager::view()
{
    if (d->mainView.isNull()) {
        d->mainView = d->createView();
    }
    return d->mainView;
}

Ui::IDocumentView* GriffonAiManager::view(BusinessLayer::AbstractModel* _model)
{
    Q_UNUSED(_model)
    return view();
}

Ui::IDocumentView* GriffonAiManager::secondaryView()
{
    return nullptr;
}

Ui::IDocumentView* GriffonAiManager::secondaryView(BusinessLayer::AbstractModel* _model)
{
    Q_UNUSED(_model)
    return nullptr;
}

Ui::IDocumentView* GriffonAiManager::createView(BusinessLayer::AbstractModel* _model)
{
    Q_UNUSED(_model)
    return d->createView();
}

void GriffonAiManager::resetModels()
{
}

} // namespace ManagementLayer
