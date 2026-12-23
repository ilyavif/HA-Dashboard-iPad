# Build 365 — iPad test panel
Based on the successful Build 364 branch. Bundle ID, keychain identity, signing, iOS compatibility and dashboard notification handling remain unchanged.
- Detail, confirmation and light-control sheets use explicit opaque dark panels, a dimming button behind each panel, and no touch-through. Dismissal cancels rather than confirms any command. Light effect selection uses the same detail sheet.
- Confirmation dimensions remain configurable in `appearance` (confirmation_width, confirmation_height, confirmation_font_size).
- The `light` panel item supports optional nightlight_entity, nightlight_label, nightlight_font_size, nightlight_confirm and detail_width/detail_height fields. Existing single light cards still work. The supplied dashboard combines the two kitchen lights and retains the 364 thermostat dimensions.
- History REST requests include an explicit UTC Z suffix. Local display timezone remains separately configured.
- The six-month expense chart requests energy/volume units from HA and shows each reported value, a cost estimate computed at the configured current tariff, a marked incomplete current month, and dashes for unavailable months. A warning on the first available month prompts checking start-of-meter-reading artifacts. No statistics or meter values are changed; a bad initial reading in HA requires separate verification.
- Regression tests cover UTC formatting, combined light entity dependencies, expense tariff propagation, and cancellation on the backdrop; hardware/UI checks are still required.
