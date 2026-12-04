// GRIFFON : banc d'essai hors écran de l'affichage des beats dans la vue Texte du scénario,
// sur une COPIE de projet .starc (ouverte en LECTURE SEULE).
//
// Usage : tst_griffon_beats <copie.starc> <dossier plugins> <dossier captures>
//
// Charge screenplaytextplugin.dll, crée la vue Texte du scénario hors écran, puis :
//   1. compte les paragraphes « beat » visibles à l'ouverture
//   2. clique sur le bouton des beats de la barre d'outils, recompte
//   3. reclique, recompte
// Le bouton doit faire passer de « tous les beats visibles » à « aucun » (et inversement).
// Une capture PNG est faite à chaque étape.

#include <business_layer/model/screenplay/screenplay_dictionaries_model.h>
#include <business_layer/model/screenplay/screenplay_information_model.h>
#include <business_layer/model/screenplay/text/screenplay_text_model.h>
#include <business_layer/templates/text_template.h>
#include <domain/document_object.h>
#include <domain/objects_builder.h>
#include <interfaces/management_layer/i_document_manager.h>
#include <interfaces/ui/i_document_view.h>

#include <ui/widgets/text_edit/page/page_text_edit.h>

#include <QAction>
#include <QApplication>
#include <QGraphicsProxyWidget>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMap>
#include <QPluginLoader>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextBlock>
#include <QTextEdit>
#include <QTimer>
#include <QVariant>

#include <cstdio>
#include <memory>

using namespace BusinessLayer;

static int g_failures = 0;
static void out(const QString& s)
{
    std::printf("%s\n", s.toUtf8().constData());
    std::fflush(stdout);
}
static void check(bool ok, const QString& what)
{
    out(QString("%1 %2").arg(ok ? "[OK]  " : "[FAIL]", what));
    if (!ok) {
        ++g_failures;
    }
}
static void wait(QApplication& app, int ms)
{
    QTimer::singleShot(ms, &app, &QApplication::quit);
    app.exec();
}

struct Counts {
    int beats = 0;
    int visibleBeats = 0;
};
static Counts countBeats(QTextDocument* doc)
{
    Counts c;
    for (auto b = doc->begin(); b.isValid(); b = b.next()) {
        const auto t = TextBlockStyle::forBlock(b);
        if (t == TextParagraphType::BeatHeading) {
            ++c.beats;
            if (b.isVisible()) {
                ++c.visibleBeats;
            }
        }
    }
    return c;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if (argc < 4) {
        out("usage: tst_griffon_beats <copie.starc> <dossier plugins> <dossier captures>");
        return 2;
    }
    const QString starc = QString::fromLocal8Bit(argv[1]);
    const QString pluginsDir = QString::fromLocal8Bit(argv[2]);
    const QString pngDir = QString::fromLocal8Bit(argv[3]);

    QVector<QPair<QString, QByteArray>> texts;
    QMap<QString, QByteArray> screenplays;
    QString structure;
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", "ro");
        db.setDatabaseName(starc);
        db.setConnectOptions("QSQLITE_OPEN_READONLY");
        if (!db.open()) {
            out("Impossible d'ouvrir " + starc);
            return 2;
        }
        QSqlQuery q(db);
        q.exec("select uuid, content from documents where type = "
               + QString::number(int(Domain::DocumentObjectType::ScreenplayText)));
        while (q.next()) {
            texts.append({ q.value(0).toString(), q.value(1).toByteArray() });
        }
        //
        // ScreenplayTextManager refuse un modèle dont le modèle d'informations n'a pas de
        // document : on charge aussi les documents « scénario » (informations) et la structure,
        // pour retrouver le scénario parent de chaque texte
        //
        q.exec("select uuid, content from documents where type = "
               + QString::number(int(Domain::DocumentObjectType::Screenplay)));
        while (q.next()) {
            screenplays.insert(q.value(0).toString(), q.value(1).toByteArray());
        }
        q.exec("select content from documents where type = "
               + QString::number(int(Domain::DocumentObjectType::Structure)));
        if (q.next()) {
            structure = QString::fromUtf8(q.value(0).toByteArray());
        }
    }
    //
    // Scénario parent d'un texte : dernier élément « screenplay » qui précède le texte dans la
    // structure
    //
    auto screenplayFor = [&](const QString& _textUuid) {
        const int textPos = structure.indexOf(_textUuid);
        QString best;
        int bestPos = -1;
        for (auto it = screenplays.cbegin(); it != screenplays.cend(); ++it) {
            const int pos = structure.lastIndexOf(it.key(), textPos);
            if (pos >= 0 && pos < textPos && pos > bestPos) {
                bestPos = pos;
                best = it.key();
            }
        }
        if (best.isEmpty() && !screenplays.isEmpty()) {
            best = screenplays.firstKey();
        }
        return best;
    };

    QPluginLoader loader(pluginsDir + "/screenplaytextplugin.dll");
    const bool loaded = loader.load();
    check(loaded, "screenplaytextplugin.dll se charge" + (loaded ? QString() : " : " + loader.errorString()));
    auto manager = loaded ? qobject_cast<ManagementLayer::IDocumentManager*>(loader.instance()) : nullptr;
    if (!manager) {
        return 1;
    }

    int docIndex = 0;
    for (const auto& [uuid, xml] : texts) {
        ++docIndex;
        if (!xml.contains("beat_heading")) {
            continue;
        }
        const auto screenplayUuid = screenplayFor(uuid);
        std::unique_ptr<Domain::DocumentObject> informationData(
            Domain::ObjectsBuilder::createDocument({}, QUuid(screenplayUuid),
                                                   Domain::DocumentObjectType::Screenplay,
                                                   screenplays.value(screenplayUuid), {}));
        ScreenplayInformationModel information;
        information.setDocument(informationData.get());
        ScreenplayDictionariesModel dictionaries;
        std::unique_ptr<Domain::DocumentObject> data(Domain::ObjectsBuilder::createDocument(
            {}, QUuid(uuid), Domain::DocumentObjectType::ScreenplayText, xml, {}));
        ScreenplayTextModel model;
        model.setInformationModel(&information);
        model.setDictionariesModel(&dictionaries);
        model.setDocument(data.get());

        out(QString("\n===== Scénario %1 (%2) =====").arg(docIndex).arg(uuid));
        auto view = manager->createView(&model);
        if (!view || !view->asQWidget()) {
            check(false, "la vue Texte se crée");
            continue;
        }
        auto w = view->asQWidget();
        w->resize(1400, 1000);
        w->show();
        wait(app, 2500);

        //
        // L'éditeur (PageTextEdit, pas un QTextEdit) est posé dans une QGraphicsScene via un
        // QGraphicsProxyWidget (ScalableWrapper) : findChildren ne le voit pas directement
        //
        PageTextEdit* edit = nullptr;
        auto considerEditor = [&](QWidget* _widget) {
            if (edit != nullptr || _widget == nullptr) {
                return;
            }
            QList<PageTextEdit*> candidates = _widget->findChildren<PageTextEdit*>();
            if (auto self = qobject_cast<PageTextEdit*>(_widget)) {
                candidates.prepend(self);
            }
            for (auto e : candidates) {
                if (e->document() != nullptr && countBeats(e->document()).beats > 0) {
                    edit = e;
                    return;
                }
            }
        };
        considerEditor(w);
        for (auto gv : w->findChildren<QGraphicsView*>()) {
            if (gv->scene() == nullptr) {
                continue;
            }
            for (auto item : gv->scene()->items()) {
                if (auto proxy = qgraphicsitem_cast<QGraphicsProxyWidget*>(item)) {
                    considerEditor(proxy->widget());
                }
            }
        }
        QAction* beatsAction = nullptr;
        for (auto a : w->findChildren<QAction*>()) {
            if (a->isCheckable() && a->iconText() == QString::fromUtf8(u8"\U000F06C7")) {
                beatsAction = a;
                break;
            }
        }
        check(edit != nullptr, "éditeur de texte trouvé");
        check(beatsAction != nullptr, "bouton des beats trouvé dans la barre d'outils");
        if (!edit || !beatsAction) {
            delete w;
            continue;
        }

        auto snap = [&](const QString& step) {
            const auto c = countBeats(edit->document());
            out(QString("%1 : bouton %2, beats visibles %3 / %4")
                    .arg(step, beatsAction->isChecked() ? "ACTIF" : "inactif")
                    .arg(c.visibleBeats)
                    .arg(c.beats));
            w->grab().save(QString("%1/beats_%2_%3.png").arg(pngDir).arg(docIndex).arg(step));
            return c;
        };

        const auto c0 = snap("0_ouverture");
        check(c0.visibleBeats == (beatsAction->isChecked() ? c0.beats : 0),
              "ouverture : l'affichage correspond au bouton");

        beatsAction->trigger();
        wait(app, 1500);
        const auto c1 = snap("1_premier_clic");
        check(c1.visibleBeats == (beatsAction->isChecked() ? c1.beats : 0),
              "1er clic : l'affichage suit le bouton");
        check(c1.visibleBeats != c0.visibleBeats, "1er clic : l'affichage a changé");

        beatsAction->trigger();
        wait(app, 1500);
        const auto c2 = snap("2_second_clic");
        check(c2.visibleBeats == (beatsAction->isChecked() ? c2.beats : 0),
              "2e clic : l'affichage suit le bouton");
        check(c2.visibleBeats == c0.visibleBeats, "2e clic : retour à l'état d'ouverture");

        w->hide();
        delete w;
    }

    out(g_failures == 0 ? "\nTOUT EST OK" : QString("\nÉCHECS : %1").arg(g_failures));
    return g_failures == 0 ? 0 : 1;
}
