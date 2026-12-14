# HD2.CharacterLOD 2.0

[Télécharger la version 2.0](https://github.com/RedTheFoxx/HD2-All-LOD/releases/tag/v2.0)

Ce plugin ASI pour Hidden & Dangerous 2 et Sabre Squadron maintient le niveau de détail maximal des maillages à distance, quel que soit leur type. Le nom du fichier reste identique pour faciliter la mise à jour depuis la version 1.1.

Fermer le jeu, puis placer scripts/HD2.CharacterLOD.asi à la place de la version précédente. Conserver un seul exemplaire actif. Le chargeur ASI existant prend en compte le changement au prochain lancement. Pour revenir à la version 1.1, remplacer le fichier par sa sauvegarde HD2.CharacterLOD.asi.bak-1.1 en lui redonnant son nom d’origine.

Le plugin vise hd2.exe et HD2_SabreSquadron.exe avec LS3DF.dll de SHA-256 12c61eed2aec0c45700ad0a5ddfd7cbb3cbf0ea15ec67de155790bb24e7756ee. Il vérifie les cinq appels au sélecteur 0x5EB90 avant toute modification en mémoire (adresses relatives 0x7AA1, 0x2989E, 0x35D0E, 0x36B2E et 0x5354E). Il transmet une distance nulle au sélecteur pour tous les maillages à plusieurs niveaux disposant d’un niveau 0 exploitable. Les contrôles natifs de matériaux restent actifs. Les maillages à niveau unique, les distances générales de visibilité et les mipmaps des textures restent inchangés. La charge graphique peut augmenter.

Dans scripts/HD2.CharacterLOD.log, vérifier la version 2.0 et la mention [ACTIF] 5/5. [RENDU] signale le premier maillage admissible et [OK] confirme le niveau 0 au-delà du premier seuil sur au moins un maillage. [INACTIF] indique un échec.

## Tests

Compiler avec Zig 0.14.1 et sh build.sh. Dans un dossier de test séparé, placer des copies de LS3DF.dll et de l’ASI. Compiler avec zig cc -target x86-windows-gnu -O2 test.c -o dossier-test/hd2.exe. Ne jamais placer ce programme dans le dossier du jeu. Depuis le dossier de test, lancer wine hd2.exe conflict puis wine hd2.exe avec un préfixe isolé.

Les essais sous Wine utilisent le sélecteur réel et des maillages simulés. Ils vérifient les cinq appels, 16 valeurs du champ de type, trois distances, les niveaux absents ou incomplets et un conflit simulé. Le rendu en mission reste à vérifier.
