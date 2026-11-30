# 🐱 cats — Clever Alternative Terminal Search

Ein interaktiver Terminal-Wrapper mit Katzen-UI für Linux-Paketmanager (`pacman`, `yay`/`paru`, `apt`, `dnf`, `zypper`, `apk`, `xbps`, `emerge`, `nix`, `flatpak`, `snap`, `brew`).

## Features
- Automatische OS- und Paketmanager-Erkennung
- Gemeinsame Suche über System-Repositories, AUR und universelle Paketformate
- Hintergrund-UI mit Pfoten-Animation und automatischer Erkennung von Rückfragen
- Einfache Befehle für Suche/Installation (`-s`), Deinstallation (`-r`) und Updates (`-u`)

## Installation

```bash
sudo curl -fsSL [https://raw.githubusercontent.com/lunaylancat/cats/main/cats](https://raw.githubusercontent.com/lunaylancat/cats/main/cats) -o /usr/local/bin/cats
sudo chmod +x /usr/local/bin/cats
```

## Verwendung
cats              # Zeigt Banner, OS & aktive Backends
cats -s <NAME>    # Sucht Pakete und installiert per Auswahl
cats -r <NAME>    # Entfernt ein Paket inkl. ungenutzter Abhängigkeiten
cats -u           # Aktualisiert das gesamte System
cats -u <NAME>    # Aktualisiert ein einzelnes Paket

## About
Erstellt von Lunay Lancat — lunay.lancat.de
Inspired by [puyo](https://github.com/catcodelabs/puyo)
