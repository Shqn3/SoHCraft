package dev.sohcraft.client.item;

import dev.sohcraft.item.*;
import java.util.*;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.components.*;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

/** Searchable per-item editor; edits stay in a draft until Apply or Done succeeds. */
public final class ItemViewSettingsScreen extends Screen {
    private final Screen parent;
    private final ItemViewSettings draft = ItemViewConfig.snapshot();
    private ItemDefinition selected;
    private ItemViewSettings.View view = ItemViewSettings.View.FIRST_PERSON;
    private List<ItemDefinition> matches = ItemDefinition.ALL;
    private String search = "", status = "";
    private int left, top, panelWidth;
    private boolean updating, rotation, blocking;
    private EditBox[] fields;
    private ValueSlider[] sliders;
    private Button apply, done, previous, next, resetView, resetItem, pose;
    private static final String[] LABELS = {"Size", "X offset", "Y offset", "Z offset", "X rotation", "Y rotation", "Z rotation"};

    public ItemViewSettingsScreen(Screen parent) {
        super(Component.literal("SoHCraft item view models")); this.parent = parent;
        var mc = net.minecraft.client.Minecraft.getInstance();
        selected = mc.player != null && mc.player.getMainHandItem().getItem() instanceof ZeldaItem item ? item.definition : ItemDefinition.ALL.getFirst();
        status = ItemViewConfig.loadWarning.isEmpty() ? "" : "Settings load failed; saving keeps a backup.";
    }
    @Override protected void init() {
        panelWidth = Math.min(440, width - 16); left = (width - panelWidth) / 2; top = Math.max(3, (height - 234) / 2);
        fields = new EditBox[rotation ? 3 : 4]; sliders = new ValueSlider[fields.length];
        EditBox filter = new EditBox(font, left, top + 17, panelWidth - 144, 20, Component.literal("Search Zelda items"));
        filter.setMaxLength(80); filter.setHint(Component.literal("Search Zelda items...")); filter.setValue(search);
        filter.setResponder(value -> { search = value; filterItems(); }); addRenderableWidget(filter);
        button(rotation ? "Size / offsets >" : "Rotation >", left + panelWidth - 140, top + 17, 140, () -> { rotation = !rotation; rebuildWidgets(); });
        previous = button("<", left, top + 39, 25, () -> cycle(-1));
        next = button(">", left + panelWidth - 25, top + 39, 25, () -> cycle(1));
        int contextWidth = (panelWidth - 8) / 3;
        button("First person", left, top + 61, contextWidth, () -> chooseView(ItemViewSettings.View.FIRST_PERSON));
        button("Third person", left + contextWidth + 4, top + 61, contextWidth, () -> chooseView(ItemViewSettings.View.THIRD_PERSON));
        pose = button("Pose: Held", left + 2 * (contextWidth + 4), top + 61, contextWidth, () -> { blocking = !blocking; status = ""; updateFields(); });
        for (int i = 0; i < fields.length; i++) {
            final int index = i, parameter = i + (rotation ? 4 : 0); int y = top + 87 + i * 20;
            sliders[i] = new ValueSlider(left + 65, y, panelWidth - 160, 18, minimum(parameter), maximum(parameter), value -> {
                if (updating) return;
                updating = true; fields[index].setValue(format((float)(Math.round(value * 1000) / 1000.0))); updating = false; readFields();
            }); addRenderableWidget(sliders[i]);
            EditBox field = new EditBox(font, left + panelWidth - 90, y, 90, 18, Component.literal(LABELS[parameter]));
            field.setMaxLength(16); field.setResponder(value -> { if (!updating) readFields(); });
            fields[i] = addRenderableWidget(field);
        }
        resetView = button("Reset this view", left, top + 192, (panelWidth - 4) / 2, () -> {
            if (selected != null) draft.set(selected.key(), profile(), ItemViewSettings.bundledDefaults().get(selected.key(), profile())); updateFields(); status = "Defaults restored in draft. Click Apply or Done.";
        });
        resetItem = button("Reset both views", left + (panelWidth + 4) / 2, top + 192, (panelWidth - 4) / 2, () -> {
            if (selected != null) for (var v : new ItemViewSettings.View[]{ItemViewSettings.View.FIRST_PERSON, ItemViewSettings.View.THIRD_PERSON})
                draft.set(selected.key(), v.withBlocking(blocking), ItemViewSettings.bundledDefaults().get(selected.key(), v.withBlocking(blocking)));
            updateFields(); status = "Both views of this pose reset. Click Apply or Done.";
        });
        int buttonWidth = (panelWidth - 8) / 3;
        apply = button("Apply", left, top + 214, buttonWidth, () -> save(false));
        done = button("Done", left + buttonWidth + 4, top + 214, buttonWidth, () -> save(true));
        button("Cancel", left + 2 * (buttonWidth + 4), top + 214, buttonWidth, this::onClose);
        filterItems();
    }
    private Button button(String text, int x, int y, int w, Runnable action) {
        return addRenderableWidget(Button.builder(Component.literal(text), b -> action.run()).bounds(x, y, w, 20).build());
    }
    private void filterItems() {
        String query = search.strip().toLowerCase(Locale.ROOT);
        matches = ItemDefinition.ALL.stream().filter(item -> item.name().toLowerCase(Locale.ROOT).contains(query) || item.key().contains(query)).toList();
        if (!matches.contains(selected)) selected = matches.isEmpty() ? null : matches.getFirst();
        previous.active = next.active = matches.size() > 1; updateFields();
    }
    private void cycle(int direction) {
        if (matches.isEmpty()) return;
        selected = matches.get(Math.floorMod(matches.indexOf(selected) + direction, matches.size())); status = ""; updateFields();
    }
    private void chooseView(ItemViewSettings.View value) { view = value; status = ""; updateFields(); }
    private ItemViewSettings.View profile() { return view.withBlocking(blocking); }
    private void updateFields() {
        pose.active = selected != null && selected.shield();
        if (!pose.active) blocking = false;
        pose.setMessage(Component.literal(blocking ? "Pose: Blocking" : "Pose: Held"));
        var value = selected == null ? ItemViewSettings.Transform.DEFAULT : draft.get(selected.key(), profile());
        float[] numbers = numbers(value); updating = true;
        for (int i = 0; i < fields.length; i++) {
            int parameter = i + (rotation ? 4 : 0);
            fields[i].setValue(format(numbers[parameter])); fields[i].active = sliders[i].active = selected != null;
            fields[i].setTextColor(0xFFE0E0E0); sliders[i].refresh(numbers[parameter]);
        }
        updating = false; resetView.active = resetItem.active = selected != null; readFields();
    }
    private boolean readFields() {
        float[] numbers = numbers(selected == null ? ItemViewSettings.Transform.DEFAULT : draft.get(selected.key(), profile())); boolean valid = selected != null;
        for (int i = 0; i < fields.length; i++) {
            boolean good; int parameter = i + (rotation ? 4 : 0);
            try {
                numbers[parameter] = Float.parseFloat(fields[i].getValue());
                good = Float.isFinite(numbers[parameter]) && numbers[parameter] >= minimum(parameter) && numbers[parameter] <= maximum(parameter);
            } catch (NumberFormatException error) { good = false; }
            fields[i].setTextColor(good ? 0xFFE0E0E0 : 0xFFFF6060); valid &= good;
        }
        apply.active = done.active = valid;
        if (valid) {
            draft.set(selected.key(), profile(), new ItemViewSettings.Transform(numbers[0], numbers[1], numbers[2], numbers[3], numbers[4], numbers[5], numbers[6]));
            for (int i = 0; i < fields.length; i++) sliders[i].refresh(numbers[i + (rotation ? 4 : 0)]);
        }
        return valid;
    }
    private void save(boolean close) {
        if (!readFields()) return;
        try { ItemViewConfig.save(draft); status = "Saved. Close the menu to see your held item."; if (close) onClose(); }
        catch (Exception error) { status = "Could not save settings. Your edits are still here."; dev.sohcraft.SoHCraft.LOG.warn("Could not save item view settings", error); }
    }
    private static String format(float value) { return new java.math.BigDecimal(Float.toString(value)).stripTrailingZeros().toPlainString(); }
    private static float[] numbers(ItemViewSettings.Transform value) { return new float[]{value.scale(), value.x(), value.y(), value.z(), value.rotationX(), value.rotationY(), value.rotationZ()}; }
    private static float minimum(int parameter) { return parameter == 0 ? .1f : parameter < 4 ? -32 : -180; }
    private static float maximum(int parameter) { return parameter == 0 ? 4 : parameter < 4 ? 32 : 180; }
    @Override public void extractRenderState(GuiGraphicsExtractor g, int x, int y, float partial) {
        super.extractRenderState(g, x, y, partial);
        g.centeredText(font, title, width / 2, top + 3, -1);
        String item = selected == null ? "No matching items" : selected.name() + "  (" + (matches.indexOf(selected) + 1) + "/" + matches.size() + ")";
        g.centeredText(font, item, width / 2, top + 45, -1);
        for (int i = 0; i < fields.length; i++) g.text(font, LABELS[i + (rotation ? 4 : 0)], left, top + 92 + i * 20, 0xFFFFFFFF);
        g.text(font, (view == ItemViewSettings.View.FIRST_PERSON ? "First person" : "Third person") + (blocking ? " · blocking" : " · held") + (rotation ? " · rotation -180–180 degrees" : " · size 0.1–4 · offsets -32–32"), left, top + 169, 0xFFFFDA70);
        g.text(font, status.isEmpty() ? (rotation ? "0 = original angle. Left-hand Y/Z is mirrored." : "16 offset units = 1 block. Left-hand X is mirrored.") : status, left, top + 180, 0xFFE0E0E0);
    }
    @Override public void onClose() { minecraft.gui.setScreen(parent); }
    @Override public boolean isPauseScreen() { return false; }

    private static final class ValueSlider extends AbstractSliderButton {
        private final double min, max;
        private final java.util.function.DoubleConsumer changed;
        ValueSlider(int x, int y, int width, int height, double min, double max, java.util.function.DoubleConsumer changed) {
            super(x, y, width, height, Component.empty(), 0); this.min = min; this.max = max; this.changed = changed;
        }
        void refresh(float number) { value = (number - min) / (max - min); updateMessage(); }
        @Override protected void updateMessage() { setMessage(Component.literal(format((float)(min + value * (max - min))))); }
        @Override protected void applyValue() { changed.accept(min + value * (max - min)); }
    }
}
