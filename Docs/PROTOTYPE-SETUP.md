# BTD-VR Prototype 0.1 — Setup

This first code prototype provides wave spawning, waypoint enemies, cash/lives/wave HUD hooks, simple auto-targeting towers, projectiles, and mouse/touch tower placement.

## Create the Unity scene
1. Use Unity 6 and create a 3D project.
2. Create a scene named `Prototype`.
3. Add a flat Plane for the play area.
4. Add empty GameObjects along a path; name them `Path_0`, `Path_1`, etc. Put them in order and assign them to GameManager's `pathPoints`.
5. Create an enemy prefab: Capsule with collider, Enemy component. Assign it to GameManager's `enemyPrefab`.
6. Create a projectile prefab: small Sphere with Projectile component (no Rigidbody required).
7. Create a tower prefab: Cube or simple model, Tower component, and assign projectile prefab. Optional child empty named `FirePoint`, assign to Tower.
8. Add GameManager to an empty object. Set the path and enemy prefab. Optional: assign TextMeshPro text fields for cash, lives, and wave.
9. Add TowerPlacement to an empty object. Assign tower prefab, camera, and ground layer. Set cost to match tower's cost.
10. Press Play. Waves spawn automatically; towers can be placed with mouse click on the ground.

## Prototype controls
- Mouse click / touchscreen tap: place a tower at the ground hit point (if cash is available).
- Towers automatically target enemies in range and fire projectiles.
- Enemies follow the assigned waypoint path; reaching the end reduces lives.
- Popping enemies grants cash. Waves get larger and enemies gain health.

## Notes / next iteration
- This is a basic desktop/touch input test, not yet a Quest VR build.
- VR controller ray placement, grabbing/rotating the board, proper UI, tower upgrades/sell, visual polish, and balancing are upcoming.
- Use Unity's TextMeshPro package for optional HUD text.