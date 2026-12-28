{
  description = "BalladOS - a 64-bit operating system using the Limine bootloader";

  inputs = {
    nixpkgs.url = "https://channels.nixos.org/nixpkgs-unstable/nixexprs.tar.zst";
  };

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];

      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f system nixpkgs.legacyPackages.${system});

      # Architecture name as understood by GNUmakefile.
      archFor = system:
        if system == "x86_64-linux" then "x86_64"
        else if system == "aarch64-linux" then "aarch64"
        else throw "BalladOS: unsupported system ${system}";

      limineVersion = "12.12.0";

      makePackage = system: pkgs:
        let
          arch = archFor system;
          lib = pkgs.lib;

          sources = {
            limine = pkgs.fetchurl {
              url = "https://github.com/Limine-Bootloader/Limine/releases/download/v${limineVersion}/limine-binary.tar.gz";
              hash = "sha256-x59Bfb2o9DHGkH8TBtqDIF/kIAEw19UBF4bSkOhg/0A=";
            };

            freestanding-c-hdrs = pkgs.fetchFromGitHub {
              owner = "osdev0";
              repo = "freestanding-c-hdrs";
              rev = "72a1e0986226ffbeb950c0cce9ba2ffb48ed422d";
              hash = "sha256-5GEQVCvZC1pAbjoN7+YPC6pU/jLgHiMgjTuVLE+1VQA=";
            };

            freestanding-lgrt = pkgs.fetchFromGitHub {
              owner = "osdev0";
              repo = "freestanding-lgrt";
              rev = "ad8e7c78ae2068d020358f89c01df897ed0b0959";
              hash = "sha256-POz+hdForFhAdU1n7Aw5eVZhr7O6lRbcjcyPTbveT7k=";
            };

            gmake-toolchain-helper = pkgs.fetchFromGitHub {
              owner = "osdev0";
              repo = "gmake-toolchain-helper";
              rev = "8866b21e6066c4e2103109feaf3d5c51f85f673c";
              hash = "sha256-Gli0s8TR+ZRTEuMgVuMgW8KWqHXlorEw72y75gzNDPg=";
            };

            limine-protocol = pkgs.fetchFromGitHub {
              owner = "Limine-Bootloader";
              repo = "limine-protocol";
              rev = "877c2d4c50e170575f8b8e7fbf7b8fa89b1dc157";
              hash = "sha256-fsaTbKHw6wAalMM7pBG5zTBEs0fVzyQHjKvnmYBDiyk=";
            };
          };
        in
        pkgs.stdenv.mkDerivation {
          pname = "ballad-os";
          version = "unstable";

          src = ./.;

          nativeBuildInputs = with pkgs; [
            gnumake
            xorriso
            gptfdisk
            mtools
          ] ++ lib.optionals (arch == "x86_64") [ nasm ];

          # Populates the dependencies that GNUmakefile would otherwise fetch
          # over the network, then mark them as already obtained.
          preBuild = ''
            cp ${sources.limine} limine-binary.tar.gz

            mkdir -p kernel/freestanding-c-hdrs kernel/freestanding-lgrt \
                     kernel/gmake-toolchain-helper kernel/limine-protocol
            for dep in \
              freestanding-c-hdrs:${sources.freestanding-c-hdrs} \
              freestanding-lgrt:${sources.freestanding-lgrt} \
              gmake-toolchain-helper:${sources.gmake-toolchain-helper} \
              limine-protocol:${sources.limine-protocol}; do
              name="''${dep%%:*}"
              path="''${dep#*:}"
              cp -r "$path/." "kernel/$name/"
              chmod -R u+w "kernel/$name"
            done
            touch kernel/.deps-obtained
          '';

          buildPhase = ''
            runHook preBuild
            make ARCH=${arch} all
            runHook postBuild
          '';

          installPhase = ''
            runHook preInstall
            mkdir -p "$out"
            cp "template-${arch}.iso" "$out/ballad-os-${arch}.iso"
            ln -s "ballad-os-${arch}.iso" "$out/template-${arch}.iso"
            runHook postInstall
          '';

          meta = with pkgs.lib; {
            description = "BalladOS bootable ISO image";
            platforms = systems;
          };
        };

      makeDevShell = system: pkgs:
        let
          arch = archFor system;
        in
        pkgs.mkShell {
          packages = with pkgs; [
            gnumake
            gcc
            clang
            lld
            binutils
            nasm
            xorriso
            gptfdisk
            mtools
            qemu
            git
            curl
            cacert
            gzip
            gnutar
            findutils
            coreutils
            which
          ];

          shellHook = ''
            export SSL_CERT_FILE="${pkgs.cacert}/etc/ssl/certs/ca-bundle.crt"
            export GIT_SSL_CAINFO="$SSL_CERT_FILE"
            echo "BalladOS development shell (ARCH=${arch})"
            echo "Build with: make        or   make all-hdd"
            echo "Run with:   make run    or   make run-hdd"
          '';
        };

      makeRunApp = system: pkgs:
        let
          arch = archFor system;
          ballad = self.packages.${system}.default;
          qemu = pkgs.qemu;
          ovmf = pkgs.OVMF.fd;
          runner = pkgs.writeShellScriptBin "run-ballad-os" ''
            set -e
            vars="$(mktemp)"
            trap 'rm -f "$vars"' EXIT
            cp "${ovmf.variables}" "$vars"
            chmod u+w "$vars"
            ${qemu}/bin/qemu-system-${arch} \
              -M q35 -m 2G \
              -device qemu-xhci \
              -device usb-kbd \
              -device usb-mouse \
              -drive if=pflash,unit=0,format=raw,file="${ovmf.firmware}",readonly=on \
              -drive if=pflash,unit=1,format=raw,file="$vars" \
              -cdrom "${ballad}/ballad-os-${arch}.iso" \
              "$@"
          '';
        in
        {
          type = "app";
          program = "${runner}/bin/run-ballad-os";
          meta = {
            description = "Run BalladOS in QEMU";
          };
        };
    in
    {
      packages = forAllSystems (system: pkgs: rec {
        default = ballad-os;
        ballad-os = makePackage system pkgs;
        iso = ballad-os;
      });

      apps = forAllSystems (system: pkgs: rec {
        default = run;
        run = makeRunApp system pkgs;
      });

      devShells = forAllSystems (system: pkgs: {
        default = makeDevShell system pkgs;
      });

      checks = forAllSystems (system: pkgs: {
        default = self.packages.${system}.default;
      });

      formatter = forAllSystems (system: pkgs: pkgs.nixfmt);
    };
}
