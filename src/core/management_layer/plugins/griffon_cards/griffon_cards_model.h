#pragma once

#include <QIdentityProxyModel>
#include <QPointer>

namespace BusinessLayer {
class ScreenplayTextModel;
class TextModelItem;
} // namespace BusinessLayer

namespace BusinessLayer {

/**
 * @brief GRIFFON : modèle des cartes, couche de sécurité au-dessus du texte du scénario
 *
 * Proxy « identité » posé sur ScreenplayTextModel : les cartes affichent exactement les
 * éléments du modèle de texte (actes, séquences, scènes), donc toute modification faite dans
 * l'éditeur se reflète immédiatement sur les cartes, et inversement.
 *
 * La seule chose qu'il change, c'est le déplacement (moveRows), appelé par le moteur de cartes
 * au glisser-déposer. Dans STARC, ce déplacement était transmis tel quel au modèle de texte, ce
 * qui pouvait :
 *  - poser une scène à l'intérieur d'une autre scène, ou après le pied d'un acte ;
 *  - insérer une scène juste avant du texte « orphelin », qui se retrouvait alors rattaché à
 *    cette scène ;
 *  - fusionner le déplacement avec la dernière frappe dans une seule étape d'annulation.
 *
 * Ici chaque déplacement est :
 *  1. validé (seules les scènes et les dossiers bougent, vers une racine ou un dossier, jamais
 *     dans leur propre descendance) ;
 *  2. isolé dans sa propre étape d'annulation (Ctrl+Z annule exactement le déplacement) ;
 *  3. vérifié : on prend une empreinte de tout le texte avant et après ; si le moindre
 *     paragraphe a disparu ou changé, le déplacement est annulé immédiatement.
 */
class GriffonCardsModel : public QIdentityProxyModel
{
    Q_OBJECT

public:
    explicit GriffonCardsModel(QObject* _parent = nullptr);
    ~GriffonCardsModel() override;

    /**
     * @brief Modèle de texte du scénario sous-jacent
     */
    ScreenplayTextModel* textModel() const;
    void setTextModel(ScreenplayTextModel* _model);

    /**
     * @brief Élément du modèle de texte pour un index de ce modèle (ou du modèle source)
     */
    TextModelItem* itemForIndex(const QModelIndex& _index) const;
    QModelIndex indexForItem(TextModelItem* _item) const;

    /**
     * @brief Déplacement sécurisé (voir description de la classe)
     */
    bool moveRows(const QModelIndex& _sourceParent, int _sourceRow, int _count,
                  const QModelIndex& _destinationParent, int _destinationRow) override;

    /**
     * @brief Déplacer un élément directement après un autre (ou au début du parent si
     *        _afterSibling == nullptr), avec les mêmes garanties que moveRows
     */
    bool moveItemSafely(TextModelItem* _item, TextModelItem* _afterSibling,
                        TextModelItem* _parent);

    /**
     * @brief Annuler le dernier déplacement fait depuis les cartes par le déplacement inverse
     * @return false si ce n'est pas possible (le texte a changé depuis, ou aucun déplacement) :
     *         l'appelant utilise alors l'annulation standard du modèle
     * @note L'annulation standard de STARC rejoue des patchs diff-match-patch sur tout le XML,
     *       ce qui peut figer l'application quand plusieurs déplacements sont annulés de suite
     */
    bool undoLastMove();

    /**
     * @brief Empreinte du contenu textuel complet du scénario (sans les blocs de correction
     *        générés automatiquement), utilisée pour vérifier qu'un déplacement ne perd rien
     */
    static QByteArray contentFingerprint(TextModelItem* _root);

signals:
    /**
     * @brief Un déplacement a été refusé ou annulé pour protéger le texte
     */
    void moveRejected(const QString& _reason);

private:
    /**
     * @brief Recharger les cartes depuis le modèle, après la fin du traitement en cours
     */
    void scheduleRefresh();

    /**
     * @brief Déplacement sécurisé ; _isUndo : retour exact à une position d'origine, sans
     *        correction de la position ni mémorisation dans l'historique
     */
    bool moveItemImpl(TextModelItem* _item, TextModelItem* _afterSibling, TextModelItem* _parent,
                      bool _isUndo);

    class Implementation;
    QScopedPointer<Implementation> d;
};

} // namespace BusinessLayer
