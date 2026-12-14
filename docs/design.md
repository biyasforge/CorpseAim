# Corpse Aim — design

Working title. Raise-dead spells (Reanimate Corpse, Raise Zombie, Revenant, Dread Zombie, Dead Thrall, and every
modded spell, scroll or staff with a Reanimate effect) aim themselves at a corpse they can actually raise.

Status: design + scaffold (2026-12-14). Not built for release, not tested in game.

## The problem

Vanilla raise-dead spells are **Aimed, Fire and Forget** (checked in Skyrim.esm and MysticismMagic.esp: delivery 2
for all five vanilla spells). They fire a small invisible missile that has to touch a ragdoll. In a fight you end up
hunting for the exact pixel of a body lying in a corner, and a miss costs the magicka.

## Existing mod: Smart Reanimation SKSE (Nexus 177781)

It exists, MIT, source on GitHub (RedyellowUnit/SmartReanimate), v1.2 (Aug 2026). Not installed in Salim's setup.
Reasons to build our own instead of using it:

| | Smart Reanimation | Corpse Aim |
|---|---|---|
| Spells covered | the 5 vanilla forms, hard-coded | any spell/scroll/staff with a Reanimate effect (Mysticism, Undeath, Necrom, Necrotic, Necromantic Grimoire, Bonecaller, ...) + INI list for scripted ones |
| How it works | rewrites the 5 spell forms' delivery to Self in combat (global: NPC necromancers casting the same spells are affected too), then casts again on the chosen body | leaves every form untouched; turns the player's own projectile toward the body |
| Which body | always "strongest", never what you look at | crosshair cone first (what you look at), fallback nearest/strongest; three modes |
| Out of combat | vanilla only | configurable |
| Your manual aim | ignored in combat | kept when the crosshair is already on a valid body |
| Settings | search radius | ~20 INI settings, menu later |
| Spell Hotbar / Payload Interpreter | author says maybe incompatible | handled: we act on the projectile, which every casting path produces |
| Preview | none | optional glow on the body that will rise |

If both are installed they coexist: in combat Smart Reanimation removes the projectile, so we do nothing; out of
combat we aim. The log says so.

## How it works

1. **Find the spells** (data loaded): every `SpellItem`, `ScrollItem` and `EnchantmentItem` with an effect of
   archetype Reanimate, plus `sExtraSpells`, minus `sIgnoredSpells`. All logged with their plugin, level limit,
   delivery and projectile type.
2. **Redirect** (hook `MissileProjectile` vtable slot `UpdateImpl`, 0xAB SE/AE, 0xAC VR): on the first frame of a
   missile whose shooter is the player and whose spell is a raise spell, choose a body and set the projectile's
   velocity (same speed) and angles toward the body's world-bound centre, and `desiredTarget` to it. Optional steering
   for `fSteerSeconds` keeps nudging it (ragdolls slide).
3. **Choose** (pure core, unit-tested):
   - candidates: dead, loaded, enabled actors within `fMaxRange` (`TES::ForEachReferenceInRange`).
   - rules out: already commanded (a thrall now), over the spell's level (`magnitude + iLevelBonus`), spell/effect
     conditions false, fully resisted, user exclusions (keywords, plugins), no line of sight (option).
   - Crosshair mode: smallest `angle/cone + distanceWeight * distance/range` inside the cone; nothing in the cone ->
     `sFallback` (None / Nearest / Strongest). Nearest and Strongest modes ignore the crosshair.
   - `bRespectManualAim`: crosshair already on a valid body -> spell untouched.
4. **Preview** (hook `PlayerCharacter::Update`, slot 0xAD): while a raise spell is charging/ready in a hand, the
   chosen body glows (default vanilla `LifeDetectedUndead`, Skyrim.esm 0x0AAEB3, so no new assets). Renewed, never
   stacked.

The game still applies the spell: conditions, level limit, Enhanced Reanimation's extras, Conjuration Limit Fix,
Summon Actor Limit Overhaul all work as before, because we only change where the missile flies.

## Compatibility rules followed

- No forms edited, no ESP: DLL + INI only (the load order has 252/254 full plugins).
- Hooks are vtable slots, chained: we keep and call whatever was in the slot (game or another mod), and log which
  module owned it before us, so a clash is visible in `CorpseAim.log`.
- Player projectiles only: NPC necromancers are never touched.
- Known related mods are detected and logged with how we coexist (see `src/Compat.cpp`).
- Versions: CommonLibSSE-NG + Address Library, one DLL for SE 1.5.97 and AE 1.6.x. Salim's game runs 1.6.1170 via
  the GTS runtime swapper (the exe on disk is 1.7.104; no Address Library for that yet). VR compiles but is untested;
  the preview is off in VR.

## Settings (Data/SKSE/Plugins/CorpseAim.ini)

Written with defaults on first run. `config/CorpseAim.ini` is the shipped copy. See the comments in the file.
An in-game page (SKSE Menu Framework, like Tactical Combat) is phase 2.

## Risks to check in game (phase 1 test plan)

1. Projectile update thread: the world scan must run on the main thread. The plugin logs a warning once if a
   projectile update runs elsewhere; if it does, move the choice to the cast event and only steer in the hook.
2. Does changing `linearVelocity` on frame 1 change the missile's flight on 1.6.1170? (Homing-projectile mods do the
   same.) If not, fall back to hooking the launch (`Projectile::Launch` call in the caster) and change the angles in
   `LaunchData` before the missile exists.
3. Missile collision with a ragdoll at the world-bound centre: try 10 bodies of each size (skeever, wolf, human,
   troll). If misses happen, aim at the `NPC Spine2 [Spn2]` node.
4. `HasLineOfSight` on corpses (it is tuned for living actors). If it fails often, replace with a ray cast.
5. Level limit with Mysticism perks: compare `iLevelBonus = 0` against what the game accepts.
6. Each casting path: hand cast, dual cast, Spell Hotbar NG, TactiCast auto-cast, scroll, staff.
7. Coexistence: TDM target lock on, SmoothCam presets, Enhanced Reanimation (decapitated bodies).

## Phases

1. Scaffold (this): core + tests, hooks, INI, logging. Build, then the test plan above.
2. In-game settings page (SKSE Menu Framework), hot reload, per-spell overrides.
3. Optional: TrueHUD marker instead of a shader; "raise the next body" hotkey to cycle the choice; followers' raise
   spells.
4. Release: Nexus page, GitHub repo (only with Salim's go-ahead).
