{ lib
, stdenv
, cmake
, ninja
, pkg-config
, qt6
, libarchive
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "lufsus";
  version = "1.0.0";

  # Каталог build/ не должен попадать в исходники пакета: иначе Nix считает
  # его корнем проекта и ищет tests/ внутри уже собранной копии.
  src = lib.cleanSourceWith {
    src = lib.cleanSource ./.;
    name = "lufsus-source";
    filter =
      path: type:
      let
        base = baseNameOf (toString path);
      in
      !(base == "build" || base == ".direnv" || base == "result");
  };

  strictDeps = true;

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    qt6.wrapQtAppsHook
  ];

  buildInputs = [
    libarchive
    qt6.qtbase
  ];

  cmakeFlags = [
    (lib.cmakeBool "LUFUS_BUILD_TESTS" true)
    (lib.cmakeBool "LUFUS_WITH_LIBARCHIVE" true)
    "-DCMAKE_BUILD_TYPE=Release"
  ];

  doCheck = true;

  meta = {
    description = "Нативная утилита записи ISO и IMG-образов на USB-накопители";
    longDescription = ''
      Lufsus записывает ISO и IMG-образы на USB-накопители: выбор носителя с
      защитой системных дисков, схема разделов MBR или GPT, целевая система BIOS
      или UEFI, файловая система FAT32, NTFS, ext4 или exFAT, режим побайтовой
      записи DD и проверка носителя на битые блоки.
    '';
    license = lib.licenses.gpl3Plus;
    mainProgram = "lufsus";
    platforms = lib.platforms.linux;
  };
})