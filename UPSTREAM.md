# Upstream and License

This repository is an incremental derivative of:

- Project: `Kisketch/rm-autoaim`
- URL: https://github.com/Kisketch/rm-autoaim
- Pinned commit: `c53910f02090571e16797a9e1e590782f2f7a646`
- License: MIT
- License file: `LICENSE`

The upstream detector, pose, tracker and evaluation implementations are kept
for auditability. The qidian-specific assignment additions are:

- offline target-video demo;
- short-lived target memory during armor flash/dropout;
- Minecraft-style square hit particles and damage text;
- assignment documentation and result videos.

The Minecraft-style effect is original code in
`include/autoaim/qidian_hit_effect.hpp` and `src/qidian_hit_effect.cpp`.
