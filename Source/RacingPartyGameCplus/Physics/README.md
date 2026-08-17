# Arcade Vehicle Physics

An arcade car handling model built for this project: torque-curve powertrain,
raycast suspension, slip-curve tires, and an explicit drift state machine on top.

This is an original implementation. It is not a port of any decompiled game
code, and nothing here is derived from another game's binary or source.

---

## Why this instead of Chaos Vehicles

Chaos Vehicles is a simulation-oriented model. It is good at being a car and bad
at being an *arcade* car, because the behaviour you want — grip that plateaus
instead of collapsing, a slide the player can hold indefinitely, automatic
countersteer, yaw assist that rotates the car toward where you are pointing —
all has to fight the built-in tire and suspension solvers.

This system runs on a plain simulating rigid body instead. Every frame it:

1. traces four suspension rays,
2. runs a fixed-timestep loop predicting what the body's velocity *would* be
   under suspension, tire, aero and assist forces,
3. hands the resulting velocity change to Chaos as a single impulse.

Collision, gravity and contact resolution stay with the engine. Handling is
entirely ours. `ChaosVehiclesPlugin` can stay enabled — nothing here uses it.

---

## Files

| File | What it does |
| --- | --- |
| `MWVehicleTypes.h` | Enums, wheel/drift/input structs, unit conversion helpers |
| `MWVehicleTuning.h/.cpp` | `UMWVehicleTuning` data asset — every tunable value for one car |
| `MWEngine.h/.cpp` | Torque curve, rev limiter, engine braking, turbo spool, nitrous |
| `MWTransmission.h/.cpp` | Gear ratios, auto-shift scheduling, clutch, differential split |
| `MWTireModel.h/.cpp` | Slip ratio/angle, grip curves, friction circle, wheel spin |
| `MWSuspension.h` | Spring, damper, bump stop, anti-roll (header-only) |
| `MWDriftController.h/.cpp` | Drift state machine, yaw assist, countersteer, scoring |
| `MWChassisComponent.h/.cpp` | Main simulation and force integration |
| `MWVehiclePawn.h/.cpp` | Player pawn: input, camera, wheel meshes, speedbreaker |

---

## Setup

### 1. Build

`Physics/` is already on the module include path (`RacingPartyGameCplus.Build.cs`),
so headers can be included unqualified: `#include "MWChassisComponent.h"`.

Regenerate project files and build:

```
# Windows
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ^
    RacingPartyGameCplusEditor Win64 Development ^
    -Project="<path>\RacingPartyGameCplus.uproject" -WaitMutex
```

Or right-click the `.uproject` → *Generate Visual Studio project files*, then
build the `RacingPartyGameCplusEditor` target.

### 2. Create a tuning asset

Content Browser → **Miscellaneous → Data Asset** → pick `MWVehicleTuning`.
Name it something like `DA_Tuning_Coupe`.

The defaults are a ~1480 kg RWD coupe and are already drivable. Torque and grip
curves auto-populate on first load, so you can leave them empty until you want
to shape them by hand.

### 3. Make the vehicle Blueprint

Create a Blueprint from `MWVehiclePawn` (`BP_Car`). It already contains:

- `CollisionBody` (`UStaticMeshComponent`, root, simulating) — the rigid body
- `VehicleMesh` (skeletal, visual only)
- `Wheel_FL` / `Wheel_FR` / `Wheel_RL` / `Wheel_RR` (visual only)
- `SpringArm` + `Camera`
- `Chassis` (`UMWChassisComponent`)

Then:

1. **CollisionBody** — assign a simple convex or box mesh roughly the size of the
   car. Confirm *Simulate Physics* is on. Do not use a complex collision mesh;
   the suspension rays do the ground work, and a heavy collision mesh only makes
   contacts unstable.
2. **VehicleMesh** — assign the car's skeletal mesh, collision disabled.
3. **Wheel meshes** — assign the wheel static mesh to each of the four.
4. **Vehicle Tuning** — assign your data asset.
5. **Chassis → Wheel Configs** — four entries in the order **FL, FR, RL, RR**:

   | Field | Meaning |
   | --- | --- |
   | `RestPosition` | Wheel centre in body space, cm. Measure it off the mesh. |
   | `bSteering` | `true` for the two fronts |
   | `bHandbrake` | `true` for the two rears |

   The X value is forward, Y is right, Z is up. Front wheels get positive X,
   rears negative. Left wheels get negative Y.

   Leaving this empty gets you a generic saloon layout and a warning in the log,
   which is fine for a first drive but wrong for your actual mesh.

### 4. Input

Create an `InputMappingContext` (`IMC_Vehicle`) and these `InputAction`s:

| Action | Value type | Suggested binding |
| --- | --- | --- |
| `IA_Throttle` | Axis1D | `W` / Gamepad Right Trigger |
| `IA_Brake` | Axis1D | `S` / Gamepad Left Trigger |
| `IA_Steering` | Axis1D | `A`/`D` (negate `A`) / Left Stick X |
| `IA_Handbrake` | Digital | `Space` / Gamepad Face Button Bottom |
| `IA_Nitrous` | Digital | `Left Shift` / Gamepad Right Shoulder |
| `IA_Speedbreaker` | Digital | `Left Ctrl` / Gamepad Left Shoulder |
| `IA_ShiftUp` | Digital | `E` |
| `IA_ShiftDown` | Digital | `Q` |
| `IA_LookAround` | Axis1D | Mouse X |
| `IA_ResetVehicle` | Digital | `R` |

Assign the context and all ten actions in the `Input` category on `BP_Car`, and
set `Input Mapping Priority` to 0.

For a keyboard steering axis, add a **Negate** modifier on the `A` key binding
so it produces -1. For throttle/brake on keys, no modifier is needed.

### 5. Game mode

Set your GameMode's *Default Pawn Class* to `BP_Car`, or place one in the level
and set *Auto Possess Player* to *Player 0*.

### 6. Drive it

Tick **Chassis → Draw Debug** to see suspension rays, contact normals, per-wheel
load, slip, and a speed/gear/RPM readout. Turn it off before shipping.

---

## Tuning guide

Work in this order. Each step depends on the one before it.

**Ride height and suspension.** If the car sags into the ground, `TravelLength`
is too short or the spring rates are too soft for `MassKg`. As a starting point,
a spring rate near `MassKg × 0.6` N/cm per corner holds a car at roughly half
travel. If it pogos after a bump, raise `ReboundDamping`. If it slams through
jumps, raise `BumpStopRate`.

**Grip level.** `FrontPeakFriction` / `RearPeakFriction` set overall cornering
grip. Around 1.0 is a road car, 1.8–2.0 is arcade-grippy, above 2.5 is on rails.
Make the rear slightly higher than the front for a stable car, slightly lower if
you want it loose.

**Understeer / oversteer balance.** In order of how much they move the needle:
rear-vs-front peak friction, `CentreOfMassForwardOffset` (forward = more
understeer), front-vs-rear anti-roll bar (stiffer front = more understeer), aero
downforce split.

**Acceleration.** `MaxTorqueNm` and the gear ratios. If it bogs off the line,
first gear is too tall or `PeakSlipRatio` is too low. If it spins its wheels
uselessly, lower `MaxTorqueNm` or raise rear grip.

**Top speed.** `TopSpeedKph` plus `DragCoefficient`. The limiter is a rising
drag penalty rather than a hard clamp, so the car eases into its top speed.

**Drift feel.** This is where the arcade character lives:

- `SaturatedGripFraction` (in `Tires`) — the single most important value. High
  (0.75–0.85) means grip plateaus past the peak and slides are controllable.
  Drop it toward 0.4 and the car snaps away the moment it lets go.
- `DriftRearGrip` — lower sustains longer slides.
- `YawAssistTorque` — how hard the car rotates toward your steering mid-drift.
- `DriftThrustN` — how much speed you keep through a slide. Zero this and
  drifting becomes strictly slower than gripping, which kills the mechanic.
- `CountersteerAssist` (in `Steering`) — how much the game catches slides for
  the player. 0 is raw, 1 is very forgiving.
- `SpinoutAngle` — past this the assist reverses and straightens the car, so
  overcooking a drift recovers instead of spinning.

**Stability.** If the car feels twitchy at speed, raise `YawDamping`. If it tips
onto two wheels, lower `CentreOfMassHeightOffset` (more negative) and raise
`RollStabilisation`.

---

## Reading state for UI, audio and VFX

Everything is exposed as BlueprintPure on the chassis component:

```cpp
Chassis->GetForwardSpeedKph();      // speedometer
Chassis->GetEngineRPM();            // tachometer
Chassis->GetEngineRPMFraction();    // engine audio pitch
Chassis->GetCurrentGear();          // gear readout, shift audio
Chassis->GetNitrousLevel();         // nitrous meter
Chassis->GetBoostLevel();           // turbo whistle
Chassis->GetDriftInfo();            // state, slip angle, score, multiplier
Chassis->GetMaxSlipMagnitude();     // tire smoke / skid audio intensity
Chassis->GetAllWheelStates();       // per-wheel contact, load, slip, surface
```

Per-wheel tire smoke: spawn when `Wheel.SlipMagnitude > 0.3` and
`Wheel.bGrounded`, at `Wheel.ContactPoint`, scaling with `SlipMagnitude`.

Three delegates fire from the component:

- `OnGearChanged(Previous, New)` — shift audio, HUD flash
- `OnDriftStateChanged(NewState)` — drift UI in/out
- `OnLanded(ImpactSpeed)` — landing thump, camera shake, suspension audio

---

## Notes and current limits

- **Substepping.** Fixed 120 Hz by default with leftover time carried across
  frames. Raise `SubstepFrequency` for very high top speeds; `MaxSubsteps` caps
  the cost so a frame hitch cannot stall the game.
- **Runs on the game thread.** The simulation ticks in `TG_PrePhysics` and
  applies one impulse per frame. That is deliberate — suspension raycasts against
  the game-thread world are straightforward here, whereas moving to
  `AsyncPhysicsTickComponent` would mean querying the Chaos scene directly. If
  you later need determinism for networked racing, that is the port to make.
- **Not networked.** There is no replication. Multiplayer needs client-side
  prediction with server reconciliation, which is a project of its own.
- **Wheel meshes are visual.** They are placed from simulation state each frame,
  so they cannot collide. All ground interaction is the four rays.
- **One body per car.** Trailers or articulated vehicles would need a second
  body and a constraint.

The existing Chaos-based `RacingPartyGameCplusPawn` and its variants are
untouched. Both systems can coexist while you compare them.
