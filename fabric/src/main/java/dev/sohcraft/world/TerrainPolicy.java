package dev.sohcraft.world;

/** A world-owned switch and reset generation. Old chunk masks are harmless after a reset. */
public record TerrainPolicy(boolean enabled, int generation) {
    public static final TerrainPolicy DEFAULT = new TerrainPolicy(false, 0);
    public TerrainPolicy {
        if (generation < 0) throw new IllegalArgumentException("Negative terrain generation");
    }
    public TerrainPolicy withEnabled(boolean value) { return new TerrainPolicy(value, generation); }
    public TerrainPolicy reset() { return new TerrainPolicy(enabled, Math.addExact(generation, 1)); }
    public boolean accepts(int chunkGeneration) { return generation == chunkGeneration; }
}
