# [NMRiH2: Unchained] Custom Difficulty

A Plan B native C++ mod for [NMRiH2: Unchained](https://github.com/dysphie/nmrih2_unchained) that hooks `UKAttributeSet_Global` (Steam build `27282489`) to expose independent sliders for **loot density, threat level, zombie spawn rate (up to x16), zombie type distribution, per-type max counts, selection/respawn cooldowns, ammo spawns, and movement speed**.

一个基于方案 B（直接 Hook `UKAttributeSet_Global`）的 C++ 原生 Mod，提供 6 大类独立可调滑块，覆盖**资源密度、物资刷出、刷怪密度/威胁度、僵尸种别倍率、刷怪总量与速率（最高 x16）、分种别上限与冷却及移速**。

---

## Configuration Mode (`config.ini` vs UI) / 配置来源切换

- **`UseConfigFile`（默认开启 / Default ON）**：
  - **ON（推荐托管服务器使用）**：自动读取 mod 目录下的 `config.ini`（首次启动若不存在会自动生成默认模板）。编辑 `config.ini` 后会在运行中约 5 秒内自动热重载，也可在切图或聊天输入 `!diff` 时立即重载。
  - **OFF**：改用游戏内 **MODS > Custom Difficulty** 页面上的滑块与开关。

## Example: Beginner Loot + Nightmare x8 / 示例：新手资源 + 梦魇刷怪 x8

1. Select **NIGHTMARE** on the **HOST** page.
2. In **MODS > Custom Difficulty**:
   - **Loot Override Mode** = `ON` (keeps loot sliders at `1.0` to override Nightmare's loot penalties back to Beginner density)
   - **Zombie Override Mode** = `OFF` (multiplies on top of Nightmare's base spawn values)
   - **Zombie Spawn Rate** = `8.0`
   - **Shambler / Runner / Prime Max Count** = `8.0`
3. Start the match.

> **Performance warning / 性能提示**：Values like `8.0`–`16.0` can spawn a very large number of zombies and significantly increase CPU/AI pathfinding load on the host.

---

## Setting Groups / 滑块分组

- **Loot / Resource Density（资源密度 / 物资刷出）**
  - `LootOverride`, `AmmoSpawn`, `WeaponSpawn`, `UtilitySpawn`, `SupplySpawn`, `FirearmMinAmmo`, `FirearmMaxAmmo`, `AmmoBoxAmmo`
- **Spawn Rate & Threat（刷怪总量/速率 & 威胁度）**
  - `ZombieOverride`, `ZombieSpawnRate`, `ThreatTimeScale`, `MaxThreatBonus`
- **Zombie Type Multipliers & Distribution（僵尸种别倍率与分布）**
  - `PrimeChanceAdd`, `RunnerChanceAdd`, `ShamblerDistribution`, `RunnerDistribution`, `PrimeDistribution`
- **Per-Type Max Count & Cooldowns（分种别上限与冷却）**
  - `ShamblerMaxCount`, `RunnerMaxCount`, `PrimeMaxCount`, `ShamblerCooldown`, `RunnerCooldown`, `PrimeCooldown`
- **Movement Speed（僵尸移速）**
  - `ZombieSpeed` (applies to Walker, Runner, Prime, Shambler, and Crawler)
- **Diagnostics（日志报告）**
  - `LogReport` (when enabled, logs all 32 `UKAttributeSet_Global` vanilla vs modified values and hook interceptions to `game\Unchained\unchained.log`)
  - Type `!diff` in chat anytime to manually dump the current live report to screen and log.

All values are computed from recorded vanilla `BaseValue` / `CurrentValue` snapshots so live slider changes never double-multiply, and disabling the mod restores vanilla values cleanly.

---

## Building / 从源码构建

Requires Visual Studio C++ (MSVC, C++20) and `nmrih2_unchained` cloned next to this folder:

```text
workspace/
  nmrih2_unchained/
  nmr2u_custom-difficulty/
```

- `build.bat` — compiles `mod.dll`
- `build.bat test` — compiles and runs `tests\test_custom_difficulty.cpp`
- `build.bat zip` — packs `custom-difficulty.zip` from `HEAD` + `mod.dll`

---

## Installing / 安装方法

1. Put `custom-difficulty.zip` through **MODS > ADD MOD** in Unchained.
2. Enable **Custom Difficulty** and approve the native C++ mod prompt.
3. Host-only (`Side=host`); clients do not need to install it.

---

## License

PolyForm Noncommercial License 1.0.0 — see [LICENSE](LICENSE).
