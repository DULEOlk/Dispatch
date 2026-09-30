# Preparation slot border sprites

The Widget derives from `UPreparationSlotWidgetBase`. Normal/hover/pressed button brushes use the normal frame; the hover texture is on `Image_HoverFrame`, a hit-test-invisible overlay. Runtime presentation fades it in over 0.15s and out over 0.20s, with synchronized warm fill/ink contrast and brief press shading. Clicking one of the three slots now moves the shared dossier view to the resident empty preparation sheet; item/inventory binding remains future work.

Source design: `docs/narrative/ui/images/commission-preparation-slot-combined-concept-2026-09-25.png`.

| File | Purpose |
|---|---|
| `T_PreparationSlot_Frame_Normal.png` | Dark sepia ink frame for empty or filled slots. |
| `T_PreparationSlot_Frame_Hover.png` | Dark red ink accent for hover or focus. |

Both PNGs are 1254×1254 RGBA with a transparent center and exterior. They contain only the ink border. Use the same square draw size for both; do not place text, item art, or a paper background inside the texture.

`/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot` uses the normal frame for the full-area `Button` and the hover frame as a separate overlay. Its independent `Border_Interior` supplies the warm brown tint. The plus/empty label and collapsed item art/name are separate named layers. Three instances sit in `WBP_CommissionDispatch > Canvas_PreparationPlaceholders > Box_PreparationSlots`; the parent assigns distinct slot indices and routes clicks to the same adjacent selection sheet. Real item binding and filled-slot presentation remain future work.

2026-09-26 correction: `Size_Slot > Canvas_SlotLayers` now paints `Border_Interior` at Z=0 with proportional 11%–89% anchors, then the full-area button/frame at Z=1. Tint must never be a child painted over the frame. The plus is now `Overlay_Add` with two ink strokes, not `Text_Add`. `Image_Item` and `Text_ItemName` are both runtime Collapsed and hidden in the designer: UMG design-time visibility does not respect runtime Collapsed alone. Future item binding must explicitly manage those preview/empty-state flags. The dossier horizontal row geometry was not changed.

The hover sprite was generated from the normal sprite and has about 1–3 pixels of outer-bound difference at source resolution; the separate overlay avoids a hard frame swap. The PNGs have corresponding imported Unreal textures. Opening the preparation sheet does not yet choose an item or change commission rules.
