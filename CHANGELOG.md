# Changelog

All notable changes to this project are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [2.0.0] - 2026-12-05

### Added

- Native achievement toast via `ToastRequestPacket` (a built-in PUA glyph and the player's own language).
- Per-player i18n for the achievement toast and the chat broadcast.
- Recipe behaviour pack (`8 gold blocks + 1 apple`) shipped inside the mod folder.
- Per-world achievement persistence in `config/granted.txt`.

### Changed

- Upgraded to LeviLamina 26.60 (Minecraft 26.60.5) and rebuilt as a client-side mod.
- Achievement triggers now come from item-acquisition events (`Player::inventoryChanged` and `PlayerPickUpItemEvent`).
