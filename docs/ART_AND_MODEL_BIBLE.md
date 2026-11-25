# Art & Model Bible

## Shared visual language
Physically based materials; believable scale; clean silhouettes; dark graphite/steel base with cool cyan energy accents and restrained amber warnings. Use consistent roughness/metalness logic and emissive intensity. Keep the hero, drone, nodes and portal visually readable from gameplay camera distance.

## Hero — required focal model
- Role: lone explorer/guardian entering the research district.
- Shape: athletic human proportions, full-body futuristic armor, helmet with narrow blue/cyan visor, layered shoulder/chest/forearm/shin plates, dark undersuit, restrained illuminated seams; optional short/long dark cape only if animation/physics can be handled cleanly.
- Palette: dark navy/black, silver/steel armor panels, cyan-blue emissive accents.
- Must support: idle, walk, run, jump, land, interact, turn, hit reaction only if damage exists.
- Model production sheet required before final model: front/back/left/right/3-quarter, helmet/chest/gauntlet/boots close-ups, palette, approximate height/proportions, armor material breakdown, skeleton/rig plan.

## Security drone — required enemy
- Compact hovering surveillance/security machine; central red/orange sensor; articulated or ring/rotor silhouette; dark metal body.
- Needs idle hover, patrol movement, alert pose/light, pursuit motion and shutdown/defeat state only if defeat is implemented.
- Keep silhouette distinct from any future combat robot.

## Power node — required prop
- Industrial terminal/pylon with readable screen/core; inactive dark state and active cyan energy state; clear interaction point.
- Create one reusable configurable asset with three level instances, not three unrelated models.

## Gateway — required environment focal point
- Monumental circular or architectural ring structure, blue energy field, clear locked/unlocked states.
- Use layered geometry and controlled VFX; avoid overly expensive translucent effects.

## Environment kit — required modular pieces
- Floor/wall/ceiling modules, support beams, door frame, light strips, consoles, cables, railings, stairs/ramps, signage, barriers, crates and landmark structures.
- Use consistent scale grid and pivots. Provide collision for gameplay surfaces and interactive objects.

## Optional later models
Boss mech, combat robots, NPC scientists/guards, hover car, flying ship, extra weapons, inventory items and collectibles. These are not required for the core vertical slice.

## Modeling acceptance
- Correct scale/pivot/orientation.
- Clean normals and no obvious mesh defects.
- Collision suitable for gameplay.
- UVs/material slots where needed.
- LODs or Nanite decision appropriate to mesh and engine.
- Texture sizes and material complexity appropriate to hardware.
- Rig/animation compatibility verified in engine.
- Asset source/license recorded.
