// GRIFFON : banc d'essai hors écran du module de cartes, sur une COPIE de projet .starc
//
// Usage :
//   tst_griffon_cards_moves <copie.starc> <dossier plugins> [dossier captures] [cas]
//
// Sans [cas] (mode complet) :
//   1. charge griffoncardsplugin.dll (QPluginLoader), crée la vue Cartes et compte les cartes
//   2. joue une série de déplacements via GriffonCardsModel (début, fin, milieu, début d'acte,
//      fin d'acte) et vérifie après chacun que le texte est intact
//   3. annule les 5 déplacements par undoLastMove() (comme 5 Ctrl+Z dans la vue Cartes),
//      10 s max chacun, et vérifie texte + ordre des scènes après chaque annulation, puis le XML
//   4. déplacement + modification de texte : undoLastMove() doit refuser (false) sans rien casser
//
// Avec [cas] = debut | fin | milieu | acte | deux : un déplacement (deux pour « deux ») puis
//   l'annulation STANDARD du modèle (model.undo(), le Ctrl+Z de l'éditeur de texte), 60 s max.
//
// Le fichier .starc est ouvert en LECTURE SEULE : rien n'est écrit dedans.
#include <business_layer/model/screenplay/screenplay_dictionaries_model.h>
#include <business_layer/model/screenplay/screenplay_information_model.h>
#include <business_layer/model/screenplay/text/screenplay_text_model.h>
#include <business_layer/model/text/text_model_folder_item.h>
#include <business_layer/model/text/text_model_group_item.h>
#include <business_layer/model/text/text_model_text_item.h>
#include <business_layer/templates/text_template.h>
#include <core/management_layer/plugins/griffon_cards/griffon_cards_model.h>
#include <domain/document_object.h>
#include <domain/objects_builder.h>
#include <interfaces/management_layer/i_document_manager.h>
#include <interfaces/ui/i_document_view.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QGraphicsItem>
#include <QGraphicsView>
#include <QPluginLoader>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTimer>
#include <QVariant>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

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

//
// Chien de garde : si une étape dépasse son délai, on écrit TIMEOUT et on quitte le processus
// (un blocage dans le modèle ne peut pas être interrompu autrement)
//
class Watchdog
{
public:
    Watchdog()
        : m_thread([this] { run(); })
    {
    }
    ~Watchdog()
    {
        m_stop = true;
        m_thread.join();
    }
    void arm(int seconds, const QString& label)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_label = label.toStdString();
        m_deadline = now() + seconds * 1000LL;
    }
    void disarm()
    {
        m_deadline = 0;
    }

private:
    static long long now()
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
    void run()
    {
        while (!m_stop) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            const long long deadline = m_deadline;
            if (deadline != 0 && now() > deadline) {
                std::lock_guard<std::mutex> lock(m_mutex);
                std::printf("[FAIL] TIMEOUT : %s (délai dépassé, processus arrêté)\n",
                            m_label.c_str());
                std::fflush(stdout);
                std::_Exit(3);
            }
        }
    }

    std::atomic<bool> m_stop{ false };
    std::atomic<long long> m_deadline{ 0 };
    std::mutex m_mutex;
    std::string m_label;
    std::thread m_thread;
};

class TestModel : public ScreenplayTextModel
{
public:
    using ScreenplayTextModel::toXml;
};

static bool isScene(TextModelItem* i)
{
    return i && i->type() == TextModelItemType::Group
        && static_cast<TextModelGroupItem*>(i)->groupType() == TextGroupType::Scene;
}
static bool isFolder(TextModelItem* i)
{
    return i && i->type() == TextModelItemType::Folder;
}

// Liste ordonnée de tous les paragraphes (type + texte), hors blocs de correction
static void paragraphs(TextModelItem* item, QStringList& list)
{
    if (item->type() == TextModelItemType::Text) {
        auto t = static_cast<TextModelTextItem*>(item);
        if (!t->isCorrection() && !t->isCorrectionContinued()) {
            list << QString::number(int(t->paragraphType())) + "|" + t->text();
        }
        return;
    }
    for (int r = 0; r < item->childCount(); ++r) {
        paragraphs(item->childAt(r), list);
    }
}
static QStringList sortedParagraphs(TextModelItem* root)
{
    QStringList l;
    paragraphs(root, l);
    l.sort();
    return l;
}
static QString textOf(TextModelItem* item)
{
    QStringList l;
    paragraphs(item, l);
    return l.join("\n");
}
static void scenes(TextModelItem* item, QVector<TextModelItem*>& list)
{
    for (int r = 0; r < item->childCount(); ++r) {
        auto c = item->childAt(r);
        if (isScene(c)) {
            list << c;
        } else if (isFolder(c)) {
            scenes(c, list);
        }
    }
}
static QVector<TextModelItem*> scenesOf(TextModelItem* root)
{
    QVector<TextModelItem*> l;
    scenes(root, l);
    return l;
}
static QString sceneName(TextModelItem* s)
{
    if (s == nullptr) {
        return "«?»";
    }
    auto g = static_cast<TextModelGroupItem*>(s);
    return QString("«%1»").arg(g->heading().left(50));
}
static TextModelTextItem* firstTextOf(TextModelItem* item)
{
    for (int r = 0; r < item->childCount(); ++r) {
        auto c = item->childAt(r);
        if (c->type() == TextModelItemType::Text) {
            auto t = static_cast<TextModelTextItem*>(c);
            if (!t->isCorrection() && !t->isCorrectionContinued() && !t->text().isEmpty()) {
                return t;
            }
        } else if (auto t = firstTextOf(c)) {
            return t;
        }
    }
    return nullptr;
}

// Vérifie : même multiensemble de paragraphes, texte de chaque scène identique
static void verifyIntegrity(TextModelItem* root, const QStringList& sortedBefore,
                            const QHash<TextModelItem*, QString>& sceneTexts, const QString& label)
{
    const auto now = sortedParagraphs(root);
    check(now == sortedBefore,
          QString("%1 : aucun paragraphe perdu/modifié (%2 paragraphes)").arg(label).arg(now.size()));
    const auto sc = scenesOf(root);
    int changed = 0;
    for (auto s : sc) {
        if (!sceneTexts.contains(s) || sceneTexts.value(s) != textOf(s)) {
            ++changed;
            out("        scène modifiée ou inconnue : " + sceneName(s));
        }
    }
    check(changed == 0 && sc.size() == sceneTexts.size(),
          QString("%1 : texte de chaque scène intact (%2 scènes)").arg(label).arg(sc.size()));
}

static TextModelItem* firstFolderWithScenes(TextModelItem* root)
{
    for (auto s : scenesOf(root)) {
        if (isFolder(s->parent())) {
            return s->parent();
        }
    }
    return nullptr;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if (argc < 3) {
        out("usage: tst_griffon_cards_moves <copie.starc> <dossier plugins> [dossier captures] "
            "[debut|fin|milieu|acte|deux]");
        return 2;
    }
    const QString starc = QString::fromLocal8Bit(argv[1]);
    const QString pluginsDir = QString::fromLocal8Bit(argv[2]);
    const QString pngDir = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QString();
    const QString isolatedCase = argc > 4 ? QString::fromLocal8Bit(argv[4]) : QString();
    Watchdog watchdog;

    // --- lecture seule du projet
    QVector<QPair<QString, QByteArray>> texts;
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
    }
    out(QString("Documents « texte du scénario » trouvés : %1").arg(texts.size()));

    // --- plugin (mode complet seulement)
    ManagementLayer::IDocumentManager* manager = nullptr;
    QPluginLoader loader(pluginsDir + "/griffoncardsplugin.dll");
    if (isolatedCase.isEmpty()) {
        const bool loaded = loader.load();
        check(loaded,
              "griffoncardsplugin.dll se charge" + (loaded ? QString() : " : " + loader.errorString()));
        manager = loaded ? qobject_cast<ManagementLayer::IDocumentManager*>(loader.instance())
                         : nullptr;
        check(manager != nullptr, "le plugin expose IDocumentManager (GriffonCardsManager)");
    }

    ScreenplayInformationModel information;
    ScreenplayDictionariesModel dictionaries;
    int docIndex = 0;
    for (const auto& [uuid, xml] : texts) {
        ++docIndex;
        if (xml.isEmpty()) {
            continue;
        }
        std::unique_ptr<Domain::DocumentObject> data(Domain::ObjectsBuilder::createDocument(
            {}, QUuid(uuid), Domain::DocumentObjectType::ScreenplayText, xml, {}));
        TestModel model;
        model.setInformationModel(&information);
        model.setDictionariesModel(&dictionaries);
        model.setDocument(data.get());

        // Pile de changements, comme DocumentChangeStorage::documentChangeAt (0 = plus récent)
        QVector<QPair<QByteArray, QByteArray>> changes;
        QObject::connect(&model, &AbstractModel::contentsChanged,
                         [&](const QByteArray& u, const QByteArray& r) { changes.append({ u, r }); });
        QObject::connect(&model, &AbstractModel::undoRequested, [&](int step) {
            if (step >= 0 && step < changes.size()) {
                const auto c = changes.at(changes.size() - 1 - step);
                model.undoChange(c.first, c.second);
            }
        });

        auto root = model.itemForIndex({});
        auto sc = scenesOf(root);
        if (sc.size() < 8) {
            continue;
        }
        int folders = 0;
        for (int r = 0; r < root->childCount(); ++r) {
            folders += isFolder(root->childAt(r));
        }
        out(QString("\n===== Scénario %1 (%2) =====").arg(docIndex).arg(uuid));
        out(QString("Scènes : %1, actes à la racine : %2").arg(sc.size()).arg(folders));

        const auto originalXml = model.toXml();
        const auto originalSorted = sortedParagraphs(root);
        QStringList originalOrdered;
        paragraphs(root, originalOrdered);
        QHash<TextModelItem*, QString> sceneTexts;
        for (auto s : sc) {
            sceneTexts.insert(s, textOf(s));
        }

        GriffonCardsModel cards;
        cards.setTextModel(&model);
        QObject::connect(&cards, &GriffonCardsModel::moveRejected,
                         [](const QString& r) { out("        moveRejected : " + r); });

        // =================================================================================
        // Mode « cas isolé » : déplacement(s) puis annulation STANDARD (model.undo())
        // =================================================================================
        if (!isolatedCase.isEmpty()) {
            const auto folder = firstFolderWithScenes(root);
            int undos = 1;
            bool ok = false;
            QString what;
            if (isolatedCase == "debut") {
                auto s = sc.last();
                what = "dernière scène " + sceneName(s) + " → début du scénario";
                ok = cards.moveItemSafely(s, nullptr, root);
            } else if (isolatedCase == "fin") {
                auto s = sc.first();
                what = "première scène " + sceneName(s) + " → fin du scénario";
                ok = cards.moveItemSafely(s, root->childAt(root->childCount() - 1), root);
            } else if (isolatedCase == "milieu") {
                auto s = sc.at(sc.size() / 2);
                auto t = sc.at(sc.size() / 2 + 3);
                what = "scène " + sceneName(s) + " → après " + sceneName(t);
                ok = cards.moveItemSafely(s, t, t->parent());
            } else if (isolatedCase == "acte") {
                TextModelItem* s = nullptr;
                for (auto c : sc) {
                    if (c->parent() != folder) {
                        s = c;
                    }
                }
                what = "scène " + sceneName(s) + " → début d'un acte/séquence";
                ok = folder && s && cards.moveItemSafely(s, nullptr, folder);
            } else if (isolatedCase == "deux") {
                auto s1 = sc.at(sc.size() / 2);
                auto t1 = sc.at(sc.size() / 2 + 3);
                auto s2 = sc.at(1);
                auto t2 = sc.at(4);
                what = "deux déplacements successifs puis 2× Ctrl+Z";
                ok = cards.moveItemSafely(s1, t1, t1->parent())
                    && cards.moveItemSafely(s2, t2, t2->parent());
                undos = 2;
            } else {
                out("Cas inconnu : " + isolatedCase);
                return 2;
            }
            check(ok, "[" + isolatedCase + "] " + what);
            out(QString("        changements enregistrés par le(s) déplacement(s) : %1")
                    .arg(changes.size()));
            QStringList namesBefore;
            for (auto s : sc) {
                namesBefore << sceneName(s);
            }
            verifyIntegrity(root, originalSorted, sceneTexts,
                            "[" + isolatedCase + "] après déplacement");
            for (int i = 0; i < undos; ++i) {
                QElapsedTimer t;
                t.start();
                watchdog.arm(60, QString("[%1] Ctrl+Z standard n°%2").arg(isolatedCase).arg(i + 1));
                model.undo();
                watchdog.disarm();
                out(QString("        [%1] Ctrl+Z standard n°%2 : %3 ms")
                        .arg(isolatedCase)
                        .arg(i + 1)
                        .arg(t.elapsed()));
            }
            QStringList now;
            paragraphs(model.itemForIndex({}), now);
            check(now == originalOrdered,
                  "[" + isolatedCase + "] Ctrl+Z standard : scénario d'origine restauré");
            if (now != originalOrdered) {
                // Diagnostic : texte perdu / dupliqué, ou seulement ordre ?
                auto nowSorted = now;
                nowSorted.sort();
                out(QString("        diagnostic : %1 paragraphes (origine %2), même contenu trié : %3")
                        .arg(now.size())
                        .arg(originalOrdered.size())
                        .arg(nowSorted == originalSorted ? "oui (seul l'ordre diffère)" : "NON"));
                QStringList missing = originalSorted, extra = nowSorted;
                for (const auto& p : nowSorted) {
                    missing.removeOne(p);
                }
                for (const auto& p : originalSorted) {
                    extra.removeOne(p);
                }
                for (const auto& p : missing.mid(0, 5)) {
                    out("        manquant : " + p.left(90));
                }
                for (const auto& p : extra.mid(0, 5)) {
                    out("        en trop  : " + p.left(90));
                }
                int first = 0;
                while (first < now.size() && first < originalOrdered.size()
                       && now.at(first) == originalOrdered.at(first)) {
                    ++first;
                }
                out(QString("        1re différence au paragraphe %1 : « %2 » au lieu de « %3 »")
                        .arg(first)
                        .arg(now.value(first).left(70), originalOrdered.value(first).left(70)));
                const QStringList& before = namesBefore;
                QStringList after;
                for (auto s : scenesOf(model.itemForIndex({}))) {
                    after << sceneName(s);
                }
                out(QString("        scènes : %1 après Ctrl+Z (origine %2), même ordre des en-têtes : %3")
                        .arg(after.size())
                        .arg(before.size())
                        .arg(after == before ? "oui" : "non"));
            }
            check(model.toXml() == originalXml,
                  "[" + isolatedCase + "] Ctrl+Z standard : XML identique à l'origine");
            break;
        }

        // =================================================================================
        // Mode complet
        // =================================================================================

        // --- 1. vue Cartes du plugin, hors écran
        if (manager) {
            auto view = manager->createView(&model);
            check(view != nullptr && view->asQWidget() != nullptr, "la vue Cartes se crée");
            if (view && view->asQWidget()) {
                auto w = view->asQWidget();
                w->resize(1600, 1000);
                w->show();
                QTimer::singleShot(1500, &app, &QApplication::quit);
                app.exec();
                int cardItems = 0;
                for (auto gv : w->findChildren<QGraphicsView*>()) {
                    if (!gv->scene()) {
                        continue;
                    }
                    for (auto it : gv->scene()->items()) {
                        if (it->type() == QGraphicsItem::UserType + 40) {
                            ++cardItems;
                        }
                    }
                }
                out(QString("Cartes GRIFFON dessinées : %1 (scènes %2, le reste = actes/séquences)")
                        .arg(cardItems)
                        .arg(sc.size()));
                check(cardItems >= sc.size(), "au moins une carte par scène");
                if (!pngDir.isEmpty()) {
                    const auto path = QString("%1/cartes_scenario_%2.png").arg(pngDir).arg(docIndex);
                    w->grab().save(path);
                    out("Capture : " + path);
                }
                w->hide();
                delete w;
            }
        }

        // --- 2. série de déplacements
        struct Step {
            QString label;
            QVector<TextModelItem*> orderBefore;
        };
        QVector<Step> done;
        auto doMove = [&](const QString& label, TextModelItem* s, TextModelItem* after,
                          TextModelItem* parent, const std::function<bool()>& expected) {
            const auto orderBefore = scenesOf(root);
            watchdog.arm(10, "déplacement " + label);
            const bool ok = cards.moveItemSafely(s, after, parent);
            watchdog.disarm();
            check(ok && expected(), "déplacement " + label + " : " + sceneName(s));
            verifyIntegrity(root, originalSorted, sceneTexts, "déplacement " + label);
            check(scenesOf(root) != orderBefore, "déplacement " + label + " : l'ordre a changé");
            if (ok) {
                done.append({ label, orderBefore });
            }
        };

        {
            auto s = scenesOf(root).last();
            doMove("1 (dernière scène → début)", s, nullptr, root,
                   [&] { return scenesOf(root).first() == s; });
        }
        {
            auto s = scenesOf(root).first();
            doMove("2 (première scène → fin)", s, root->childAt(root->childCount() - 1), root,
                   [&] { return scenesOf(root).last() == s; });
        }
        {
            const auto cur = scenesOf(root);
            auto s = cur.at(cur.size() / 2);
            auto t = cur.at(cur.size() / 2 + 3);
            doMove("3 (milieu → 3 rangs plus loin)", s, t, t->parent(), [&] {
                const auto after = scenesOf(root);
                const int i = after.indexOf(t);
                return i >= 0 && i + 1 < after.size() && after.at(i + 1) == s;
            });
        }
        auto folder = firstFolderWithScenes(root);
        TextModelItem* actScene = nullptr;
        if (folder) {
            for (auto c : scenesOf(root)) {
                if (c->parent() != folder) {
                    actScene = c;
                    break;
                }
            }
        }
        if (folder && actScene) {
            doMove("4 (→ début d'un acte)", actScene, nullptr, folder, [&] {
                // juste après l'en-tête de l'acte (ou en premier s'il n'y en a pas)
                const int row = folder->rowOfChild(actScene);
                return actScene->parent() == folder
                    && (row == 0
                        || (row == 1 && folder->childAt(0)->type() == TextModelItemType::Text));
            });
            doMove("5 (→ fin du même acte)", actScene, folder->childAt(folder->childCount() - 1),
                   folder, [&] {
                       // dernière carte de l'acte, avant le pied éventuel
                       const int row = folder->rowOfChild(actScene);
                       const int last = folder->childCount() - 1;
                       return actScene->parent() == folder
                           && (row == last
                               || (row == last - 1
                                   && folder->childAt(last)->type() == TextModelItemType::Text));
                   });
        } else {
            out("Pas d'acte/séquence : déplacements 4 et 5 non testés.");
        }

        // --- 3. annulations par déplacement inverse (comme Ctrl+Z dans la vue Cartes)
        out(QString("\n--- %1 annulations undoLastMove() ---").arg(done.size()));
        for (int i = done.size() - 1; i >= 0; --i) {
            const auto& step = done.at(i);
            const QString label
                = QString("annulation n°%1 (de %2)").arg(done.size() - i).arg(step.label);
            QElapsedTimer t;
            t.start();
            watchdog.arm(10, label);
            const bool ok = cards.undoLastMove();
            watchdog.disarm();
            check(ok, QString("%1 : undoLastMove() = true en %2 ms").arg(label).arg(t.elapsed()));
            verifyIntegrity(root, originalSorted, sceneTexts, label);
            check(scenesOf(root) == step.orderBefore,
                  label + " : ordre des scènes identique à celui d'avant le déplacement");
        }
        QStringList nowOrdered;
        paragraphs(root, nowOrdered);
        check(nowOrdered == originalOrdered,
              "après toutes les annulations : paragraphes dans l'ordre d'origine");
        check(model.toXml() == originalXml,
              "après toutes les annulations : XML identique à l'octet près");
        check(!cards.undoLastMove(), "plus rien à annuler : undoLastMove() = false");

        // --- 4. déplacement puis modification du texte : undoLastMove() doit refuser
        {
            const auto cur = scenesOf(root);
            auto s = cur.at(2);
            auto t = cur.at(6);
            const bool moved = cards.moveItemSafely(s, t, t->parent());
            check(moved,
                  "cas texte modifié : déplacement " + sceneName(s) + " → après " + sceneName(t));
            const auto orderAfterMove = scenesOf(root);
            auto edited = firstTextOf(cur.at(10));
            const auto oldText = edited ? edited->text() : QString();
            if (edited) {
                edited->setText(oldText + " [modif test]");
                model.updateItem(edited);
            }
            check(edited != nullptr,
                  "cas texte modifié : paragraphe modifié dans " + sceneName(cur.at(10)));
            watchdog.arm(10, "undoLastMove après modification");
            const bool undone = cards.undoLastMove();
            watchdog.disarm();
            check(!undone, "cas texte modifié : undoLastMove() = false (refus attendu)");
            check(scenesOf(root) == orderAfterMove,
                  "cas texte modifié : ordre des scènes inchangé par le refus");
            auto expected = originalSorted;
            const int at
                = expected.indexOf(QString::number(int(edited->paragraphType())) + "|" + oldText);
            if (at >= 0) {
                expected[at] = QString::number(int(edited->paragraphType())) + "|" + oldText
                    + " [modif test]";
            }
            expected.sort();
            check(sortedParagraphs(root) == expected,
                  "cas texte modifié : aucun paragraphe perdu, seule la modification apparaît");
            int changed = 0;
            for (auto sc2 : scenesOf(root)) {
                if (sc2 != cur.at(10) && sceneTexts.value(sc2) != textOf(sc2)) {
                    ++changed;
                }
            }
            check(changed == 0, "cas texte modifié : les autres scènes sont intactes");
        }
        break; // un seul scénario suffit
    }

    out(QString("\nRésultat : %1")
            .arg(g_failures == 0 ? "TOUT OK" : QString("%1 ÉCHEC(S)").arg(g_failures)));
    std::fflush(stdout);
    std::_Exit(g_failures == 0 ? 0 : 1); // évite les destructeurs du plugin chargé
}
