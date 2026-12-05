package discuss;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Random;

public class ColorPalette {

    // curated pool of colors that read well on light backgrounds
    // all in the HSL sweet spot: S 55-80%, L 35-55%
    private static final String[] POOL = {
        "#4a8a6e", "#8a5a7a", "#7a5a3e", "#5a7a8a",
        "#8a7a5a", "#6a5a8a", "#5a8a7a", "#8a6a5a",
        "#5a6a8a", "#7a8a5a", "#8a5a5a", "#5a8a5a",
        "#3e5a7a", "#7a3e5a", "#c4a24e", "#4e8ac4",
        "#6e8a4a", "#8a4a6e", "#4a6e8a", "#8a6e4a",
        "#7a6a3e", "#3e7a6a", "#6a3e7a", "#4a7a5e",
        "#7a4a5e", "#5e7a4a", "#5e4a7a", "#8a4a4a",
        "#4a8a8a", "#8a8a4a", "#6a4a3e", "#3e6a4a",
    };

    /**
     * Generate a palette of n colors from the pool, seeded for consistency.
     * If seed is null, uses true random.
     */
    public static List<String> generate(int n, Long seed) {
        List<String> pool = new ArrayList<>(List.of(POOL));
        Random rng = seed != null ? new Random(seed) : new Random();
        Collections.shuffle(pool, rng);
        return pool.subList(0, Math.min(n, pool.size()));
    }

    /**
     * Generate 16 colors for the picker, with a seed for refresh consistency.
     */
    public static List<String> forPicker(Long seed) {
        return generate(16, seed);
    }
}
