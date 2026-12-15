# RetroGames translations

On MSYS2 (package `mingw-w64-x86_64-qt5-tools`) the tools are called
`lupdate-qt5` and `lrelease-qt5`.

One `RetroGames_<language>.ts` per language, edited with Qt Linguist.

- Update the texts from the sources: `sh lang/update-ts.sh`
  (CMake: `cmake --build <build> --target retrogames_lupdate`).
  `lupdate RetroGames.pro` works too where lupdate can read .pro files
  (not with MSYS2's lupdate-qt5).
- The build compiles them (lrelease) and puts the `.qm` files into the
  plugin under `:/lang/`. RetroShare loads the one of its language.
- To try a translation without rebuilding: `lrelease lang/RetroGames_de.ts`
  and copy `RetroGames_de.qm` into RetroShare's translation folder; it wins
  over the built-in one.
- New language: add its `.ts` to `TRANSLATIONS` in RetroGames.pro and to
  `RETROGAMES_TS` in CMakeLists.txt, then run lupdate.
