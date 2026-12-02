#pragma once

//
// GRIFFON : numéro de version de Griffon, affiché dans le menu, la fenêtre et « À propos ».
//
// À INCRÉMENTER avant chaque version livrée (0.8 -> 0.9 -> 0.10...), comme __version__ dans
// Galeon : griffon/deployer_griffon.ps1 refuse de déployer deux fois le même numéro, et la mise
// à jour affiche « version X -> version Y ».
//
// Ce numéro est distinct de QApplication::applicationVersion(), qui reste celui de STARC : les
// fichiers de projet enregistrent ce dernier, il ne faut pas le changer pour rester compatible
// avec Story Architect.
//
#define GRIFFON_VERSION "0.10"
