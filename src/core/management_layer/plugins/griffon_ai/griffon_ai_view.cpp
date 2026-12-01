#include "griffon_ai_view.h"

#include <QLabel>
#include <QVBoxLayout>

namespace Ui {

GriffonAiView::GriffonAiView(QWidget* _parent)
    : QWidget(_parent)
    , m_placeholder(new QLabel(this))
{
    m_placeholder->setText(QStringLiteral("GRIFFON — module IA (en construction)"));
    m_placeholder->setAlignment(Qt::AlignCenter);

    auto layout = new QVBoxLayout(this);
    layout->addWidget(m_placeholder);
}

GriffonAiView::~GriffonAiView() = default;

QWidget* GriffonAiView::asQWidget()
{
    return this;
}

} // namespace Ui
