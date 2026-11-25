# Level Design — Research District Vertical Slice

## Layout sequence
1. **Arrival platform:** safe spawn, city vista and clear route marker.
2. **Research corridor:** teaches movement and first interaction; node 1 nearby.
3. **Power chamber:** landmark hub and node 2; branching route to patrol zone.
4. **Security lane:** drone patrol and cover/alternate path; node 3 in a small side area.
5. **Gateway plaza:** central portal visible from a distance; locked until 3/3.

## Navigation principles
- One strong skyline/portal landmark visible from multiple areas.
- Lighting, architecture and signage guide without excessive waypoint clutter.
- Avoid dead ends that feel like accidental blockers.
- Add invisible blockers only where visually justified.
- Test player jump reach, navmesh, door widths, camera collision and traversal bounds.
- Keep the district compact; visual density is more valuable than map size.

## Blockout first
Use greybox primitives and simple materials. Complete the whole loop and test navigation before detailed art. Add final materials, props, VFX and audio only after layout and objectives work.
