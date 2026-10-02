{
  description = "Lufsus — нативная утилита записи ISO и IMG-образов на USB-накопители";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";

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
        lufsus = pkgs.callPackage ./default.nix { };
        default = lufsus;
      });

      apps = forAllSystems (pkgs: {
        default = {
          type = "app";
          program = "${self.packages.${pkgs.system}.lufsus}/bin/lufsus";
        };
      });

      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          name = "lufsus-dev";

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
          ];

          shellHook = ''
            echo "lufsus — окружение разработки"
            echo "  сборка:      cmake -S . -B build -G Ninja && cmake --build build"
            echo "  запуск:      cmake --build build && ./build/lufsus --demo-devices"
            echo "  тесты:       ctest --test-dir build --output-on-failure"
          '';
        };
      });

      checks = forAllSystems (pkgs: {
        # nix flake check собирает пакет и прогоняет его тесты
        lufsus = self.packages.${pkgs.system}.lufsus;
      });
    };
}