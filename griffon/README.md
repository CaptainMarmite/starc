# Mise à jour de Griffon sans tout refermer à la main

Organisation sur le PC (exemple `I:\GRIFFON`) :

```
I:\GRIFFON\lanceur-griffon.exe   lanceur stable : le raccourci GRIFFON.lnk pointe dessus
I:\GRIFFON\griffon-app-6\        une version de Griffon
I:\GRIFFON\griffon-app-7\        la version suivante
```

- Le lanceur démarre toujours la version au numéro le plus élevé (dossier complet :
  `griffon.exe`, `corelib.dll`, `plugins\`, sans `deploiement-en-cours.txt`).
- Griffon regarde toutes les 30 secondes si un dossier plus récent est apparu à côté du sien.
  Si oui : fenêtre « Nouvelle version de Griffon » + entrée de menu « Mettre à jour Griffon ».
- « Mettre à jour » : Griffon enregistre (et annule tout si l'enregistrement échoue), démarre
  `lanceur-griffon.exe --attendre <pid> <projet>`, se ferme ; le lanceur attend la fermeture
  puis ouvre la nouvelle version sur le même projet.
- Aucun fichier n'est écrasé : l'ancienne version reste là. Le déploiement ne garde que les
  2 dernières versions (~165 Mo chacune) et ne supprime jamais une version encore ouverte. Retour arrière = renommer le
  dossier le plus récent (par ex. `griffon-app-7` en `ancien-7`).
- Griffon lancé depuis un autre dossier (ex. `src\_build`) ne propose jamais de mise à jour.

Déployer une compilation : `powershell -NoProfile -ExecutionPolicy Bypass -File griffon\deployer_griffon.ps1`
(crée `griffon-app-N+1`, copie le lanceur, fait pointer `GRIFFON.lnk` sur le lanceur).

## Numéro de version

Le numéro de Griffon (ex. `0.8`) est dans `src/core/griffon_version.h` (`GRIFFON_VERSION`).
**L'incrémenter avant chaque version livrée** : le déploiement refuse de déposer deux fois le même
numéro. Il est affiché dans le menu (« Version 0.8 (base STARC 0.8.5) »), le titre de la fenêtre,
« À propos » et la fenêtre de mise à jour. Il est écrit dans `griffon-version.txt` de chaque dossier.
`QApplication::applicationVersion()` reste celui de STARC (enregistré dans les projets).
