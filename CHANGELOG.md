# Coilmines - historique des modifications

## 2.2.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 2.2.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 2.1.0 (25 déc. 2026)
- Presets dans un dossier : Load User Preset, Save User Preset et Preset Folder (clic sur la barre de presets ou clic droit) enregistrent et chargent autant de presets que voulu dans le dossier choisi, sous-dossiers compris. Un dossier par pédale, ou un seul pour toutes les pédales.
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et parcourent les presets d'usine puis ceux du dossier.
- Le menu des presets s'ouvre centré sur la barre.
- L'écran des presets n'est plus jamais vide : le nom du preset reste affiché, suivi de « * » dès qu'un réglage a changé.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Program Change n : n-ième preset du dossier. Les presets déjà enregistrés sont repris.
- Menus communs avec une majuscule à chaque mot.

## 2.0.0 (24 déc. 2026)
- Micros actifs : grave plus serré, aigus nettement plus ouverts, plateau de médiums large. L'attaque des palm mutes ressort mieux et le son reste clair sous forte saturation.
- Micros passifs : bosse et coupure des aigus plus justes sur tous les doubles et les simples bobinages ; valeurs corrigées pour quatre micros du catalogue.
- MAGNET règle maintenant la hauteur du micro sous les cordes : vers la droite il se rapproche (plus de niveau, notes graves plus épaisses et plus riches quand on joue fort, aigus propres), vers la gauche il s'éloigne (son plus doux et plus dynamique).
- Souffle : quand le micro choisi est plus brillant que celui de la guitare, le souffle de la prise n'est plus remonté dans les silences.
- Même précision de rendu à 88,2, 96 et 192 kHz.
- Menu clic droit > Engine : 2.0 (nouveau) ou 1.9 (son précédent), enregistré avec le projet.
- Potards nets pendant la rotation (plus de flou), bords plus fins.
- VU-mètres et ligne d'état sans scintillement.

## 1.9.13 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.9.12 (30 nov. 2026)
- Clic droit dans les champs de texte : meme menu que les autres clics droits du plugin, meme taille de fenetre et de police (avant : menu JUCE agrandi par le zoom de l'interface ou sans le design du plugin).
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

