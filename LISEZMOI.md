# Débit, VST3 karaoké pour rapper

Le plugin laisse passer le son et affiche ton texte en suivant la lecture de ton logiciel (FL Studio, Ableton, Reaper, Cubase...).
Sur Mac, une version AU est aussi compilée pour Logic. Une version application, sans DAW, est incluse.

## Obtenir le .vst3 sans rien installer

1. Crée un dépôt sur github.com et mets-y tout le contenu de ce dossier, y compris `.github`.
2. Ouvre l'onglet **Actions** et attends la fin de « Compiler Debit ».
3. Télécharge `Debit-Windows` ou `Debit-Mac` en bas de la page.

## Installer

- Windows : copie `Debit.vst3` dans `C:\Program Files\Common Files\VST3`.
- Mac : copie `Debit.vst3` dans `/Library/Audio/Plug-Ins/VST3`. Le plugin n'est pas signé par Apple : si macOS le bloque, autorise-le dans Réglages > Confidentialité et sécurité.

Relance ensuite le scan des plugins dans ton logiciel.

## Utiliser

1. Mets ton instru sur une piste, au tout début du projet, et Débit sur cette piste.
2. Dans Débit, clique « Choisir un mp3 » et choisis le même mp3 : c'est lui qui est analysé.
3. Écris ton texte, puis choisis un flow (pour 1, 2, 4 ou 8 mesures, ou toute la chanson) ou place chaque mot toi-même sur la grille.
   Débit ajuste le flow et les pauses au nombre de mesures de l'instru.
4. Lance la lecture dans ton logiciel : le texte suit.

Si l'instru ne commence pas au début du projet, place la tête de lecture au début de l'instru, puis étape « Instru » > Réglages > « L'instru commence à la position actuelle ».
Coupe « Son sur chaque syllabe » et « Métronome » avant d'exporter : ces sons passent dans la piste.

## Compiler sur ton ordinateur

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Il faut CMake 3.22 et Visual Studio 2022 (plus le paquet NuGet Microsoft.Web.WebView2) ou Xcode.

Linux n'est pas pris en charge tel quel : JUCE 8.0.10 y perd les messages de plus de 4 Ko entre la page et le plugin.

## Licence

Le plugin utilise JUCE 8 (AGPLv3 ou licence commerciale). Vérifie les conditions sur juce.com avant de le distribuer ou de le vendre.
