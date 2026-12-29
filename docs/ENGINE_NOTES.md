# Engine notes for TangoPC.exe

What was learned about the game while making the mod. Names are ours unless they come from the program's own class names. Addresses are RVAs.
**[read]** = seen in the program, **[live]** = confirmed in the running game, **[sim]** = simulated only, **[likely]** = inferred.

## 1. Build these notes apply to
- `TangoPC.exe`, 64-bit, 14,736,896 bytes, PE timestamp 0x6707C8EF (October 2024)
- SHA-256 `18aa7977179d87c7f832037c5f8f9ef1d9f0445b33d41c59d777fdc41ad25d18`
- Addresses are RVAs (add the module's load address; ASLR is on). After a game update, use the signatures.

## 2. Engine
- Custom engine ("Tango") on The Forge, Direct3D 12 selected in the log. [read]
- An OpenGL-style layer called NullGL sits between game and renderer, so camera code looks like
  classic OpenGL: matrix mode, load identity, frustum, load matrix. [read]
- No protective wrapper seen; code is readable on disk. C++ class names (RTTI) are present. [read]

## 3. Key functions
| Name (ours) | RVA | What it does |
|---|---|---|
| **BeginCamera** | 0x453A80 | Main hook. rcx = render camera. Sets viewport, clears, sets projection, sets view |
| GameFrame | 0x05F660 | In-game frame. Updates the camera, then calls BeginCamera at 0x05F73C |
| CameraUpdate | 0x117910 | Large CCamera update (game camera logic) |
| CameraApply | 0x11BFC0 | Sends CCamera's matrix to the render camera through SetView |
| SetView | 0x4551F0 | Inverts the camera matrix and stores the resulting view matrix at render camera +0x04 |
| SetPerspective | 0x455250 | (camera, fovY degrees, aspect, near, far) -> frustum edges |
| Frustum | 0x3EFC10 | glFrustum equivalent; accepts off-centre edges |
| SetGpuCamera | 0x3EFA50 | Saves projection, near, far, FOV to globals for later passes |
| RenderFrame | 0x1A6730 | Runs all GPU passes |

Signatures (each matches exactly once in .text; ?? = wildcard):
```
BeginCamera    48 89 5C 24 10 57 48 81 EC 90 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 80 00 00 00 C7 05 ?? ?? ?? ?? 00 00 00 00
SetPerspective 48 89 5C 24 08 57 48 83 EC 40 0F 29 74 24 30 0F 57 C0 0F 2F D8 48 8B D9 0F 29 7C 24 20 0F 28 F2 0F 28 F9 76 05 F3 0F 11 59 74
CameraApply    48 89 5C 24 18 55 56 57 48 83 EC 30 44 8B 05 ?? ?? ?? ?? 48 8B EA 48 8B 05 ?? ?? ?? ?? 48 8B D9 45 85 C0 75 4A 48 85 C0
CameraUpdate   40 55 57 41 54 41 55 41 57 48 8D AC 24 40 FE FF FF 48 81 EC C0 02 00 00 44 0F 29 84 24 80 02 00 00 44 0F 29 AC 24 30 02 00 00
RenderFrame    48 8B C4 48 89 58 20 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 F8 FB FF FF 48 81 EC D0 04 00 00 0F 29 70 B8 0F 29 78 A8
Frustum        48 83 EC 28 48 8B 0D ?? ?? ?? ?? 0F 28 E1 F3 0F 5C E0 0F 29 74 24 10 0F 29 3C 24 0F 28 E9 F3 0F 10 7C 24 50 F3 0F 58 C5
```

## 4. Render camera layout (main one: pointer at global 0xCAB688) [read]
| Offset | Field |
|---|---|
| +0x00 | flags (bits 0-1 choose what is cleared; bit 2 selects a different projection, [likely] orthographic) |
| +0x04 | 4x4 VIEW matrix (already inverted), row vectors, translation in row 3. BeginCamera multiplies it by 0x6915F90: (x, y, z) -> (x, z, -y) [read] |
| +0x44..0x50 | viewport, 4 ints |
| +0x54..0x60 | second rectangle, [likely] scissor |
| +0x64, 68, 6C, 70 | left, right, bottom, top |
| +0x74, 78 | near, far |
| +0x7C..0x88 | clear colour |
| +0xAC | vertical FOV, degrees |

BeginCamera is also called from 0x58730, 0x98270, 0x98470, 0x9A260 and 0xDA090. Only change the call
where rcx equals the pointer stored at 0xCAB688, and check whether 0x58730 is a second view or UI.

`CCamera` derives from `CWorldNode` and `CMatrix4`: vtable 0x6CB148, matrix at +0x08, position at +0x38.

## 5. Saved globals the later passes read [read]
Projection 0x504F660 | previous projection 0x504F6A0 | view 0x504F6E0 | **UI projection 0x504F720**
[read] | near 0x504F760 | far 0x504F764 | FOV 0x504F768

Ring buffers, 40,960 draws each: main 0x90 bytes/draw, previous 0x40, shading 0xC0.

## 6. Pass order in RenderFrame [read]
Shadows > Depth Prepass > Opaque > Linearize Depth > Normals From Depth > GTAO > Tiled Deferred Shading /
Deferred Shading > Deferred Lighting > Depth Of Field > Transparent > Bloom > Motion Blur > Bink Video >
Compositer > Resolution Mapper

## 7. World conventions
Z up, about 1 unit = 1 m [likely]. Object matrices are row vectors: row 0 right, row 1 forward, row 2 up, row 3 position [read, live].

## 8. Frame and draw queue [read, sim]
- `Draw(w, h)` 0xA5C30 = record + submit + present, then flips the slot at 0x4735408 (0/1) and empties the new slot's queue.
- Queue pointer 0x504FCF0, 0xA2800A0 bytes per slot. Vertices at +0, 1E0000, 320000, 500000; indices +5A0000; counts +780000 / +780004.
  8 layers from +780010, stride 0x1360010, 0x1F0 bytes per draw, count at layer +1360000. **Layer 7 = HUD/menus**, layer 6 = effects.
- Draw record: +0x150 modelview, +0x190 **texture** matrix (not projection), +0x1D4 first vertex, +0x1E8 link to last frame's draw.
- World projection is only the global 0x504F660. HUD projection is only the global 0x504F720.
- **Stereo:** patch modelviews and globals for the left eye, Draw; copy the queue to the other slot, patch for the right eye, Draw again.
  One game update, two full renders, no ghosting. Animated characters are in the queue, so both eyes get the same pose.
- Lighting is wrong with off-centre eyes, see section 14. AO uses FOV only. TAA and motion blur need last frame, so they are off in 3D.
- Settings block 0x4EB55F8: int motion blur, AO, bloom, brightness; bytes +16 TAA, +17 FXAA, +19 and +21 depth of field [likely].
- Present goes through a function pointer at 0x4715F60. Forge queue 0x47339C8 (+0 = D3D12 queue), swapchain 0x47353E8 (+8 = DXGI, +0x10 low bits = vsync).

## 9. Camera and culling [read, sim]
`CameraApply(CCamera*, mat4*)` 0x11BFC0 sets the view, builds the culling frustum (camera +0x660, from half-sizes +0x630 / +0x634) and
finds the starting room (+0x818). Feeding it the head pose makes culling follow the head. 0xCACFE0 bit 0 turns culling off (debug flag).
In-engine cutscene flag: byte 0x46DDFC4.

## 10. Player and guns [read, sim]
- Player 0 at 0x46DED00 (stride 0x630): +0x10 bit 0 valid, +0x18 CJango*, input flags +0x120.
- CJango: +0x38 position (feet), +0x60 body mesh, +0x68 box, +0x400 and +0x460 the two hand bones, +0x578 jetpack, **+0x5D8 weapon**.
- Twin pistols = CDuelWeapon (vtable 0x6CFF78); its two CBlaster (0x6CA708) are at +0x90 and +0x98.
- Weapon methods: +0x130 which hand, +0x228 muzzle matrix, +0x270 seconds between shots, +0x288 fire now, +0xF8 draw.
- `BoneWorld` 0x10DF70 gives the hand bone to drawing AND to the muzzle, so replacing it moves the visible gun and the bolt together.
- Real cadence: every fresh pull shoots at once (StartFire +0x1D0 zeroes the timer); +0x270 (0.50 s for the pistols) is only the repeat
  while holding, and the twin pistols alternate hands. The mod repeats per hand.
- `AimRedirect` 0x1870F0 is the aim assist (15 degree cone). Bolts fly along row 1 of the muzzle matrix.

## 11. Input [read, live, sim]
- An XInput stand-in does not work: SDL only accepts pads that Windows lists as real devices. it was never polled.
- The game's pad code is at 0x87400 - 0x882D0. Poll 0x87950 (method of the input state object). "Controller connected" 0x874E0(index).
  List: count 0xCAD54C, SDL handles 0xCAD558, ids 0xCAD5D8, types 0xCAD618, ready flag 0xCAD548. Gameplay uses the first pad only.
- The mod answers seven SDL calls for its own list entry: id 0x71C6, open 0x15B9F, type 0xD58A, axis 0x12CBF, button 0x16D01,
  rumble 0x4782, close 0xA411 (jump stubs). It calls the game's own connected routine to add itself.
- Button codes in the state object (+8 + code): A 6A, B 6B, X 6C, Y 6D, LB 6E, RB 6F, Back 70, Start 71, L-click 72, R-click 73,
  LT 74, RT 75, Up 76, Right 77, Down 78, Left 79. Sticks and triggers are floats at +0xE8, up is minus.
- Modern preset (primagames.com): LT free aim, LB jetpack, RT fire, RB select weapon, X action, Y scanner, A jump, B crouch/roll,
  R3 lock-on, D-pad left/right weapon, down last weapon, up flashlight. Pause is listed as Back or Start depending on the console.
- The very first button press is swallowed by the game (press any button). Log lines "Pad: ..." show what was sent and on which screen.

## 12. Hooks
Calls go through one-instruction jump stubs. The mod redirects those stubs and edits no function: CameraApply 0x14AC4, BeginCamera 0xA42F,
BoneWorld 0x99BC, AimRedirect 0x3EC7, DrawMesh 0x1460A, DrawMeshPass 0xFE5C, LampPoint 0x3698, Draw 0x3774, and the seven gamepad stubs in section 11.

## 13. Graphics card choice [read, live, sim]
The game lists cards in 0x38FC50 with IDXGIFactory6::EnumAdapterByGpuPreference (vtable +0xE8) until "not found", at most 4, then picks
one in 0x3D19E0. The factory comes from GetProcAddress("CreateDXGIFactory2"), so the mod wraps that call. The filter applies only to calls
from TangoPC.exe. The card id is also saved in TangoVR.ini [Headset] Card for starts when the headset is not connected yet; ids change
after a PC restart.

## 14. Rooms, lighting and movement [read, live]
- **Rooms:** camera +0x818 is the current room, +0x200 the position it was found for. CameraApply walks from there through the room portals
  (0x78060(to, from, room)). The game also writes +0x818 for its third person camera, so the mod starts from Jango's own room, **(Jango +0x138), each frame.
- **Lighting:** the deferred shaders rebuild the pixel position from the diagonal of the inverse projection only, so off-centre eyes light things in the
  wrong place. The mod draws a view that is symmetric left to right and moves the up/down tilt into the eye matrix.
- **Stance:** Jango +0x494: 0 standing, 1 going down, 2 crouched, 3 getting up.
- **Movement state:** Jango +0x490 (0..0x38), flags in the u32 table 0x6CB910. 0x400 = ledge, 0x800 = ladder.
- **Camera wall test:** 0x75880(room, {from, +0x10 radius, +0x20 to}, 0x2188, 0x2000, hit). Returns 1 on a hit; hit +0x10 = fraction of the way.
- **Flashlight:** 0x450C80 reads the lamp position from Jango's body mesh and crashes if that mesh was never drawn. The mod hides the body, so the light is off.
- **Quitting:** exit() (return address 0x56A2F0) can fault in d3d11.dll after the game's main code has finished. The mod then just ends the program.

## 15. Weapons [read]
- **Class tables:** CBigGun 6C8F38, CBlasterRifle 6CAB18, CGrenadeLauncher 6D3148, CHeavyGun 6D3628, CIonBlaster 6D43A8, CShoulderGun 6D9518,
  CSniperRifle 6D9D48 (two-handed), CWristDart 6DB4C8, CSnare (cable) 6D9928, CFlameThrower 6D21E8, CIdScanner 6D3A38, CCutTorch 6CFA58, CFist 6D1DD8.
- Muzzle = node (weapon +0xA0) of the weapon's own mesh (+0x90). Forward is minus row 1 on pistols and plus row 1 on big guns.
- Darts start from a node of Jango's body mesh. The cable starts at BoneWorld(node +0xA0), row 1 forward.

## 16. Added meshes, materials and effects [read, live, sim]
- Every mesh part ends in 0x3EE570 (stub 0x5D8A): mode, count, type, indices, &buffers + 0x28.
- The game's OpenGL-style layer: GenTextures 0x3EB480, TexImage 0x3EB740, DrawArrays 0x3EC680; texture table 0x5043060 (32 bytes each, 1024);
  vertex pointers 0x504FD20; material state 0x504FE30 (0x144 bytes), copied into every draw. Moving geometry is limited to 163,840 vertices a frame.
- **Hands:** the pistol's material is copied when the game draws it, then the hands are drawn with it. Shiny materials (0x3E1160) draw twice, a mirror
  pass first and the normal texture over it. Bits 0x1800 at +2 mean "texture picked by reflection"; the hands clear them.
- **Effects:** VFXEffect vtable 0x6DECC8; update 0x1B6E60 (stub 0xDBB6), draw 0x1B6630 (stub 0x13840), shape draw 0x1ACA30 (stub 0xF425).
  +0x18 resource, +0x20 matrix, +0x70 light on, +0x74 light colours, +0x98 radius, +0x118 size.
