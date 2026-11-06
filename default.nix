{ lib
, stdenv
, cmake
, ninja
, pkg-config
, qt6
, libarchive
, wimlib
, chntpw
, hivex
, p7zip
, syslinux
, grub2
, e2fsprogs
, dosfstools
, ntfs3g
, exfatprogs
, makeWrapper
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "lufus";
  version = "1.3.0";

  # Каталог build/ не должен попадать в исходники пакета: иначе Nix считает
  # его корнем проекта и ищет tests/ внутри уже собранной копии.
  src = lib.cleanSourceWith {
    src = lib.cleanSource ./.;
    name = "lufus-source";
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
    makeWrapper
    qt6.wrapQtAppsHook
    #--- lrelease обязателен: без него CMake не создаёт правило сборки .qm,
    #    а resources/lufus.qrc требует готовые файлы переводов ---
    qt6.qttools
  ];

  buildInputs = [
    libarchive
    qt6.qtbase
    #--- SVG-плагин образа Qt (imageformats/libqsvg.so). Иконки приложения —
    #    SVG, а QtBase их не читает без этого плагина: QIcon молча рисует
    #    пустоту. wrapQtAppsHook добавит каталог плагинов qtsvg в
    #    QT_PLUGIN_PATH обёртки, как для qtbase ---
    qt6.qtsvg
    #--- Windows-модификации. Это не библиотеки, а вызываемые утилиты,
    #    поэтому в PATH их нужно положить явно, в postFixup ---
    wimlib
    chntpw
    #--- hivexsh собирает BCD для Windows To Go из шаблона (hivex) ---
    hivex
    #--- BIOS-загрузчик Linux Live: syslinux для Syslinux/isolinux,
    #    grub2 для GRUB (grub-install, grub-mkimage) ---
    syslinux
    grub2
    #--- mkfs.ext4/mkfs.ext2 нужны и для ФС ext4, и для файла постоянного
    #    хранилища (файл `writable`) ---
    e2fsprogs
    #--- mkfs.vfat (FAT32), mkntfs/ntfs-3g (NTFS + крупные Windows-образы),
    #    mkfs.exfat (exFAT) ---
    dosfstools
    ntfs3g
    exfatprogs
  ];

  postFixup = ''
    #--- wimlib-imagex, reged, hivexsh, bsdtar, 7z, syslinux, grub-install, mkfs.* и
    #    ntfs-3g нужны воркеру в момент записи, а не только на этапе сборки: без
    #    PATH они не находятся, а pkexec чистит окружение. 7z к тому же —
    #    единственная читалка UDF-образов Windows (libarchive в nixpkgs собран
    #    без UDF), ntfs-3g — для NTFS-раздела крупных Windows-образов. ---
    wrapProgram $out/bin/lufus \
      --prefix PATH : ${lib.makeBinPath [ wimlib chntpw hivex libarchive p7zip syslinux grub2 e2fsprogs dosfstools ntfs3g exfatprogs ]}
  '';

  cmakeFlags = [
    (lib.cmakeBool "LUFUS_BUILD_TESTS" false)
    (lib.cmakeBool "LUFUS_WITH_LIBARCHIVE" true)
    "-DCMAKE_BUILD_TYPE=Release"
  ];

  doCheck = true;

  meta = {
    description = "Нативная утилита записи ISO и IMG-образов на USB-накопители";
    longDescription = ''
      Lufus записывает ISO и IMG-образы на USB-накопители: выбор носителя с
      защитой системных дисков, схема разделов MBR или GPT, целевая система BIOS
      или UEFI, файловая система FAT32, NTFS, ext4 или exFAT, режим побайтовой
      записи DD и проверка носителя на битые блоки.
    '';
    license = lib.licenses.gpl3Plus;
    mainProgram = "lufus";
    platforms = lib.platforms.linux;
  };
})
