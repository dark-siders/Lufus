{
  description = "lufus — нативная утилита записи ISO и IMG-образов на USB-накопители";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.11";

  outputs =
    { self, nixpkgs }:
    let
      # Только стабильные каналы: без unstable и прерий.
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];

      forAllSystems = function: nixpkgs.lib.genAttrs systems (system: function nixpkgs.legacyPackages.${system});
    in
    {
      packages = forAllSystems (pkgs: rec {
        lufus = pkgs.callPackage ./default.nix { };
        default = lufus;
      });

      apps = forAllSystems (pkgs:
        let
          lufus = {
            type = "app";
            #--- Обёртка wrapQtAppsHook сама подставляет пути к плагинам Qt,
            #    поэтому QT_QPA_PLATFORM задавать не нужно: жёсткое "wayland"
            #    ломало запуск в X11-сессии ---
            program = "${self.packages.${pkgs.system}.lufus}/bin/lufus";
          };
        in
        {
          default = lufus;
          lufus = lufus;
        });

      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          name = "lufus-dev";

          packages = with pkgs; [
            cmake
            ninja
            pkg-config
            gnumake
            patchelf
            binutils

            # Qt 6
            qt6.qtbase
            qt6.qttools
            #--- SVG-плагин образа (imageformats/libqsvg.so): без него иконки
            #    приложения (все — SVG) не отображаются ---
            qt6.qtsvg

            # Зависимость сборки и распаковки ISO
            libarchive

            # Утилиты, используемые системной частью
            util-linux
            gptfdisk
            dosfstools
            ntfs3g
            exfatprogs
            e2fsprogs
            udisks
            p7zip
            squashfsTools

            # Windows-модификации (фаза 9): работа с WIM и офлайн-правка реестра
            wimlib
            chntpw

            # Windows To Go: сборка BCD скриптом hivexsh (hivex)
            hivex

            # BIOS-загрузчик Linux Live (Syslinux/isolinux + GRUB)
            syslinux
            grub2
          ];

          shellHook = ''
            #--- devShell не оборачивается wrapQtAppsHook, поэтому путь к
            #    плагинам Qt (в т.ч. SVG) задаём сами: иначе ./build/lufus
            #    рисует иконки пустыми ---
            export QT_PLUGIN_PATH="${pkgs.qt6.qtsvg}/lib/qt-6/plugins''${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
            echo "lufus — окружение разработки"
            echo "  сборка:      cmake -S . -B build -G Ninja && cmake --build build"
            echo "  запуск:      cmake --build build && ./build/lufus --demo-devices"
            echo "  тесты:       ctest --test-dir build --output-on-failure"
          '';
        };
      });

      checks = forAllSystems (pkgs: {
        # nix flake check собирает пакет; тесты гоняются через nix develop
        lufus = self.packages.${pkgs.system}.lufus;
      });
    };
}
