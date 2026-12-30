# Three films from one harbor

Each film uses a 3840 × 2160 camera at 30 frames per second. Eight simulation ticks and 1,600 stereo pairs fit exactly inside one picture. Times in the transcripts below start at zero. The films have no dialogue. Their scores use recorded metal, wood, stone and water. The [recording credits](showcase/CREDITS.md) list the sources, permissions and cut points.

## The Last Signal

18 seconds · 540 frames · 864,000 stereo pairs

| Time | Picture and sound |
| --- | --- |
| 0:00 | A braided towline runs across the swell to a red tug. Surf and wind surround the engine. A low metal strike answers a pair of wooden knocks. |
| 0:06 | The engine gains power. The camera follows the line toward the hook as the two vessels pitch in the waves. |
| 0:09 | The percussion drops away. A latch snaps and the load comes off the line. The tug's searchlight cuts through the mist to the other wheelhouse. |
| 0:10 to 0:18 | The engine eases. The boats separate as the sea rises between them. The knocks return above a wash of water. |

At frame 270, the same recorded tick drives the hook, relay and mechanical accents. The [camera](../pkg/cli/showcase_beacon.blood) samples the two hulls and their crews four times per exposure. The [wake](../pkg/cli/showcase_beacon_water.blood) uses the recent motion of each hull.

## Load and Release

24 seconds · 720 frames · 1,152,000 stereo pairs

| Time | Case | Picture and sound | First contact or change, local tick |
| --- | --- | --- | ---: |
| 0:00 | C43 | The weave pulls apart along its red seam. A short crack cuts through the wind. | 106 |
| 0:04 | S01 | A press squeezes a clear amber rubber fender against a polished anvil. Metal rings against the low motor as the rubber compresses and springs back. | 120 |
| 0:08 | O08 | A tilted bow enters the water. A surge passes under the hull. | 93 |
| 0:12 | V02 | The brake engages. The wheel slows against the deck with a sharp scrape. | 29 |
| 0:16 | R07 | A weight breaks the span between two supports. The sound of falling debris follows the first break. | 28 |
| 0:20 | E03 | A fan of drops crosses the light. The camera descends to the first bounces as the spray scatters across the deck. | 80 |

The [six simulations](../pkg/cli/showcase_contacts.blood) supply 960 consecutive states per shot. Multiply the local tick by 200 to find the corresponding stereo pair within that shot. The edit uses the **first load** on the fender. The separate [benchmark](benchmarks.md) measures its later rebound. The [camera](../pkg/cli/showcase_solver.blood) reconstructs the motion from rest and checks the states between shutter samples, even when resuming in the middle of a shot.

## Seven Ways Through the Harbor

35 seconds · 1,050 frames · 1,680,000 stereo pairs

| Time | Recording | Picture and sound |
| --- | --- | --- |
| 0:00 | [First-person horror](../pkg/cli/proof_harbor.blood) | A flashlight searches a flooded motel lobby. A latch clicks and the glazed door rises as the TV flickers. |
| 0:05 | [Action RPG](../pkg/cli/proof_warden.blood) | The masked courier ducks the travelling weight and strikes the spring ferry’s brake. A metal hit, a key and the sound of the winch mark the route across. |
| 0:10 | [Metroidvania](../pkg/cli/proof_aqueduct.blood) | A runner finds the boots, vaults a moving gate, lights the beacon and returns. Knocks mark the landings. |
| 0:15 | [Strategy](../pkg/cli/proof_delta.blood) | A bridge closes. The workforce changes course and construction starts on the far side. A chain pulls against the wind. |
| 0:20 | [Vehicles and flight](../pkg/cli/proof_convoy.blood) | A trainer takes off and banks over a glacial reservoir to meet its escort. The propeller rises above the wind. |
| 0:25 | [Co-op](../pkg/cli/proof_relay.blood) | Two operators hold separate controls. Two clicks engage the lock. The launch passes before the barrier closes. |
| 0:30 | [Cinema](../pkg/cli/proof_beacon.blood) | The camera returns to the tow. The chain and latch meet the searchlight at 0:32.500. |

The two co-op cameras observe the same time from opposite controls. The final chapter uses frames 195 through 344 of the rescue recording. Frame 975 of this film and frame 270 of *The Last Signal* therefore describe the same release.

## Reproduce a cut

Start with the [record and replay commands](../pkg/cli/README.md#record-a-decision-and-replay-both-outcomes). The release recordings use seed `4197`. Keep the alternate decisions alongside each primary take. The [showcase commands](../pkg/cli/README.md#photograph-a-replay) check the plan, reconstruct a scene, photograph a range of frames and conform the mix with the accepted pictures. The capture and master export paths require a compatible Windows adapter.

The QuickTime masters pair full-resolution H.264 video with 48 kHz stereo PCM. The viewing copies use H.264 and stereo AAC. The release checksums refer to the distributed files. The [physics results](benchmarks.md) distinguish CPU simulations from measured device work.
