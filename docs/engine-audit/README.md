# Engine audit and roadmap

Dr. V Sr.'s read-only audit of the Grim engine at `dc30619`, with proposed upgrades. Grim is moving to Codex; these notes are preserved for that handoff.

- [Engine audit](audit.md): findings and measurements.
- [Upgrade roadmap](roadmap.md): quick wins, foundations, graphics pass, and original questions.
- [Measurement tools](../../tools/engine-audit/README.md): mesh statistics and load-time measurement.

## Related discussions

- [Issue #7: Game Engine Upgrade Master and how engine changes get routed](https://github.com/Carmizzy/Grim/issues/7)
- [Issue #9: Engine audit and upgrade roadmap](https://github.com/Carmizzy/Grim/issues/9)
- [Pause comment](https://github.com/Carmizzy/Grim/issues/9#issuecomment-7471352446)

## Later owner decisions

As recorded in the pause comment, Carmine decided on 2026-11-30:

- The graphics pass comes first.
- CI Windows compiles are fine until a full Windows build.
- The target is his AMD RX 5700 XT running at its best.
- Brock may make lighter models only if they keep their detail.
- Audio starts with placeholder beeps.
- A save is a full snapshot, including mid-level position.

The roadmap items remain proposals, not implemented changes.
