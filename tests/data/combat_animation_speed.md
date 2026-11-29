# Tactical animation-speed regression checks

`test_combat_animation_speed` links the real game runtime. It suppresses rendering
and exercises all combinations of Fast Animations and network flags. Its checks
cover defensive-fire RNG consumption during movement and rotation, cached camera
coordinates, beam-volley ordering and retargeting, point defence, retreat, missile
launch movement, Dragon Breath dissipation, gyro damage, and plasma-web selection.
`test_cmbtspec` separately covers animated normal, fast, and network paths with
presentation fakes. `test_cmbtfire` checks nested destruction with an effect callback.

The fighter-beam regression also runs the real renderer into an in-memory pixel
buffer, without game assets or a window. It compares drawn and skipped mass-driver
and gauss effects, including a partial-draw early exit, across fast/network flags.
Every frame must preserve the rules seed, restore clipping, and leave the next
gameplay roll identical. This is a focused rendering check, not a whole-battle oracle.

These tests do not replace rendered or live multiplayer testing. Before release:

1. Start from the same save and RNG state, issue the same orders, and compare normal,
   Fast Animations, and super-fast combat. Compare ship damage and status, remaining
   weapon shots, missile stacks and targets, and the rules RNG seed after each action.
2. Include beam and point-defence volleys against missiles, a gyro attack, a retreat
   under fire, proton torpedoes, Dragon Breath, plasma web, and overlapping drive blasts.
3. Cause a camera snap during a multi-step rotation. Defensive-fire range and rolls
   must not depend on where the camera started or moved.
4. Check that fast movement and missile launches still show their terminal positions,
   and that beam hit indicators remain usable when a destroyed stack disappears early.
5. Run two current multiplayer clients with different local Fast Animations settings.
   Repeat the scenarios and compare combat state and rules seeds between peers.
6. Try joining with a pre-fix client advertising `Nov 22 2026`. Admission must fail;
   two clients advertising the updated build must still be able to join.

Existing saves retain their format. Combat outcomes can change from pre-fix builds,
including normal-speed battles whose cosmetic effects previously consumed rules RNG.
