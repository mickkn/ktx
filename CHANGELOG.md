# Changelog

## Unreleased

- Added a Team Fortress mode modelled on Team Fortress 2.9: nine classes with their weapons, grenades and abilities, sentry guns and dispensers, two to four teams, and the goal logic of existing Team Fortress maps. Start it with `fortress` or `k_defmode fortress`; it has to be allowed with bit 4096 in `k_allowed_free_modes`. See the README.
- Added CTF bot support using existing `.bot` waypoint files, with optional `attack` and `defend` roles via `botcmd addbot <skill> <red|blue> <attack|defend>`. Defenders guard their flag, hunt its carrier when stolen, and recover dropped flags. Attackers steal the enemy flag or escort its carrier; flag-carrying bots return home to capture, recovering their own flag first if needed. Grappling-hook navigation is not supported.
- Frogbots now turn their view toward targets at a configurable rate, with adjustable tracking ease instead of snapping instantly to their aim.
- Added skill-scaled bunnyhopping for bots on clear, straight paths. Bunnyhop eagerness and the speed ceiling can be tuned with `k_fbskill_bunnyhop` and `k_fbskill_bunnyhop_speed`.
- Updated movement prediction to account for jump takeoff and preserve speed while bunnyhopping.
- Bots on full armor now deny an armor the enemy wants by firing a rocket at their own feet and taking it again, even when it is not their current goal. The rocket now goes into the floor rather than level behind the bot, and the bot holds back under quad, pentagram, low health, or when one hit would not bring its armor low enough.
