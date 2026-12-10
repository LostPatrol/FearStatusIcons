<!-- Keep the implementation, build and verified runtime contract current. -->
# Fear Status Icons

- Runtime payload contains only `/Game/FearStatusIcons/InitCave`, `PAF_FearStatusIcons` and their filtered registry. Every peer loads the same Pak through MINT. A valid game mode gates the host timer, including in solo play.
- The host reads the native `FSDPawn.IsFleeing` for living enemies and pushes or pops the mod's shared affliction through the stock `PawnAfflictionComponent`. The guest displays it through `HUD_EnemyTargeting_AfflictionBox`. Keep the native Fear upgrade texture as an import and the editor texture fixture outside the shipped payload.
- The ZIP with SHA-256 `A7FFAF7D79D97B90CE4303F3539761C9FB0C8E2DF901998B21EA6F7ED244F015` passed two-peer Goldberg testing on Windows Steam S07 build `27284476`. The ArmsKore Coil Gun shot, explicit native `StopFleeing` and rank 2 Fear The Beard were exercised. Natural recovery and public Steam matchmaking were not exercised.
- Stock-only tests on the same build found no matching guest transition in `IsFleeing` or `DeepPathfinderMovement.Path.State/StateBits`. `PlayFleeSound` is a one-shot cue and does not report recovery. The package does not estimate fear from those signals.
