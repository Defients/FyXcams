# FyXcams native studio design

The Controller is a Win32 desktop instrument. The optical emblem remains the
application, caption and notification-area icon. Product windows use plain
product and task names. The header holds the only large wordmark. The two
camera counts share one black inset, separate from the controls.

## Materials and type

- The header, selected camera and primary actions use crimson felt. Two
  families of short filaments cross at oblique angles. Noise is seeded in
  device pixels so fibers stay fine as the interface scales. The header has
  a separate, size-dependent lighting field. The last small and large
  swatches and repeating material brushes are cached.
- The workspace uses near black (#0A0A0D), the panel face uses graphite
  (#19191D) and the edit wells use #0E0E12. Satin light falls off along
  the top of a panel. An off-center reflection follows the raised edge.
  The face settles to a uniform color behind native controls.
- Champagne (#CEAF7D) marks instrument symbols, selection and separators.
  Brighter gold (#FFE2AC) signals focus. Live, failed and transitional
  states have text labels as well as color.
- The v1.2.1 wordmark uses the same ruby-red and metallic-gold transparent
  artwork as the website, embedded as a native executable resource. Native
  contours remain available as a fallback and constrain the activation sheen.
  No standalone image is needed in the portable folder.
  Segoe UI, Segoe MDL2 Assets and Consolas supply the remaining typography.
- A single 1.35-second eased highlight passes over the lettering at first
  activation. Its timer invalidates only the wordmark and stops at completion,
  loss of foreground, hide, minimize or disabled Windows client animations.
  The optical scale and vignette are confined to standby. Preview frames
  and browser thumbnails are letterboxed using the source aspect ratio.

## Native surfaces and ownership

| Surface | Implementation |
| --- | --- |
| Main window | `controller_layout.inl` places native controls in logical pixels. The center grows with available space. The minimum client size is 920 × 600. |
| Rendering | `inten_theme.hpp` owns shared GDI materials, buffers, control states, scrollbars and caption colors. `studio_art.hpp` owns GDI+ lettering, the optical dial and UI-thread graphics lifetime. |
| Camera bank | `main.cpp` handles selection, drag, keyboard reordering commands, preview and status. New cam creates immediately. The editable name stays in Signal routing. |
| Source browser | `source_picker.cpp` owns monitor, window and webcam tiles, disclosure, scrolling and the nonactivating hover window. A matched source is marked Current. The first Phone Link click only activates its preview. |
| Confirmations | `studio_dialog.inl` uses DialogBoxIndirectParamW, native push buttons and a selectable read-only edit for the message. Delete, discard, source size and setup default to the nondestructive choice. Escape closes the prompt. |
| Notices | Save, creation, folder, transport, capture startup, validation, registration, setup results, discovery help and About use the same dialog. If Windows cannot create it, a native notice displays the message and the requested operation is cancelled. |
| Menus | `tray_menu.inl` shares native owner-drawn rows, mnemonics and contrast-theme fallback between Actions, bank context and tray menus. Windows owns the caption system menu, standard edit context commands and combo popup input. |
| Shell | Close hides to tray when available. Explicit exit checks unsaved changes and stops owned cameras. The shell owns notifications, Explorer, elevation and device permissions. Shutdown and capture failures retain status and log reporting. |

The UI introduces no new capture loop, deployment asset, configuration field,
registration action or media-source dependency. Build Debug and Release with
the repository script. Check empty and populated banks, typed and selected
monitor indices, source matching, preview cleanup, drag, tray restoration,
focus and cancellation, and requested versus live output on a test camera.

## Confidence update

Output details occupies the row beside Start preview. Local status and the guidance line stay below the image. F1 exposes discovery help without a pointer. Hovering an inactive, clipped window selection scrolls its display once. Keyboard focus shows stationary text and typing retains native editing. F5 retries empty browser tiles. Webcam expansion lists devices without starting them. The first explicit activation explains access. Escape keeps editing in the named switch dialog.

The guide is optional. Synthetic logical layout checks cannot replace mixed-monitor, high-contrast, screen reader and keyboard walkthroughs. Check minimum-size text and all dialog states before shipping.
