package dev.sohcraft.combat;

/** Damage-only server ledger. Zelda owns healing and maximum health. */
public final class HealthExchange {
    private int session, revision;
    private float observed;
    private double delta;
    private Object owner;
    public record Snapshot(int session, int revision, double delta) {}
    public Snapshot snapshot() { return new Snapshot(session, revision, delta); }
    public void observe(Object player, float actual, int nextSession) {
        if (nextSession == 0 || !Float.isFinite(actual)) return;
        if (session != nextSession) {
            session = nextSession; revision = 0; delta = 0;
        } else if (owner == player) {
            delta += Math.min(0.0F, actual - observed);
        }
        owner = player;
        observed = actual;
    }

    public float reconcile(Object player, float actual, float capacity, int nextSession,
                           int nextRevision, float target, double baseline) {
        if (nextSession == 0 || nextRevision == 0 || !Float.isFinite(actual)
            || !Float.isFinite(target) || !Float.isFinite(capacity) || capacity <= 0
            || !Double.isFinite(baseline)) return actual;
        observe(player, actual, nextSession);
        // Reconcile every tick, including unchanged native revisions, so a
        // Minecraft gain cannot persist or erase a hit awaiting acknowledgement.
        float result = target <= 0 ? 0 : (float) Math.clamp(target + delta - baseline, 0.0, capacity);
        revision = nextRevision;
        observed = result;
        return result;
    }
}
