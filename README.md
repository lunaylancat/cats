# 🐱 cats - Clever Alternative Terminal Search

An interactive terminal wrapper with a cat-themed UI for Linux package managers (`pacman`, `yay`/`paru`, `apt`, `dnf`, `zypper`, `apk`, `xbps`, `emerge`, `nix`, `flatpak`, `snap`, `brew`).

## Features
- Automatic OS and package manager detection
- Unified search across system repositories, the AUR, and universal package formats
- Background UI with paw animations and automatic prompt detection
- Simple commands for searching/installing (`-s`), removing (`-r`), and updating (`-u`)

## Installation
Via `curl`:
```bash
sudo curl -fsSL https://raw.githubusercontent.com/lunaylancat/cats/main/cats -o /usr/local/bin/cats
sudo chmod +x /usr/local/bin/cats
```

or via [`puyo`](https://github.com/catcodelabs/puyo):
```bash
puyo lunaylancat/cats
```

## Usage
```bash
cats              # Displays banner, OS & active backends
cats -s <NAME>    # Searches for packages and installs by selection
cats -r <NAME>    # Removes a package including unused dependencies
cats -u           # Updates the entire system
cats -u <NAME>    # Updates a single package
```

## About
Created [Lunay Lancat](lunay.lancat.de)

Inspired by [puyo](https://github.com/catcodelabs/puyo)

Indexed in the [CatCodeLabs xbps-src template repository](https://github.com/catcodelabs/xbps-templates)
