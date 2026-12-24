# Build 366 — iPad wall panel

Install the IPA over Build 365 (same test bundle ID/signature). Replace the entire
Lovelace YAML for the tablet dashboard with `ipad-build-366-dashboard.yaml`.
Retain a backup of the current YAML; the previous IPA and configuration remain
available under build-365. No HA data/recorder changes are needed.

- Native side drawer: left screen edge pan takes priority over dashboard paging.
  Normal horizontal swipes away from the edge page views; switches/sliders and
  nested scrollers keep their gestures. The drawer intercepts all outside taps;
  outside tap or left swipe dismisses, selecting a view dismisses and navigates.
  Settings are reached through the drawer, not the old top triple tap. In normal
  mode the title button also opens the drawer. `ipad_menu` controls width, colors,
  labels, size and visibility of other dashboards; view title/icon/order come
  from Lovelace views.
- Boiler: the heating card's `temperature_history.series` shows live supply and
  return in its right-hand header, tap opens history for 24 hours. Remove the old
  inline graph row. Existing +/- controls and confirmation remain independent.
  `left_fraction`, `summary_font_size`, `hours_to_show`, chart size and style are
  editable. A standalone `kind: graph` remains supported for older YAML.
- Kitchen: `main_switch: true`, `show_power_in_detail: false`, same combined
  nightlight, separate optional `main_light_confirm` (defaults off as before)
  and `nightlight_confirm`. `main_switch_scale` and `nightlight_switch_scale`
  resize the respective switches. Tap the icon/title/status, not the switch,
  to open brightness, color temperature and effects.
- Power: `detail_on_tap`, `detail_title`, `detail_hours` and
  `detail_appearance` control the large history overlay. Heating and power
  history defaults to 92% screen width and 85% height, with larger axes,
  configurable inset, line width and sampling limit. Recorder points are not
  fabricated to fill missing history.
- Expenses: tap any cell on a resource row (not the total). Default 12 months,
  explicit per-resource `history_months`, chart `history_appearance`
  on the expense card or per resource. Water remains unconfigured, and missing
  history is displayed as unavailable rather than zero. Current month remains
  marked, costs use the current tariff (not historical tariffs).
- Physical-screen, gesture, graph, switch and installation verification on iPad
  Air/iOS 12.5.8 remains required after CI succeeds.
