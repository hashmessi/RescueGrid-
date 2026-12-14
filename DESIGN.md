---
name: RESCUEGRID Design System
description: Apple HIG and Meta-inspired offline emergency intake and split-pane triage UI over ESP32 LittleFS.
colors:
  canvas-bg: "#f2f2f7"
  surface: "#ffffff"
  surface-secondary: "#f5f6f8"
  surface-hover: "#f8f9fb"
  text-primary: "#1c1e21"
  text-secondary: "#525866"
  text-tertiary: "#65676b"
  accent: "#0866ff"
  accent-hover: "#0051d4"
  accent-soft: "#e7f3ff"
  danger: "#dc2626"
  danger-soft: "#fef2f2"
  warn: "#d97706"
  warn-soft: "#fef3c7"
  ok: "#16a34a"
  ok-soft: "#ecfdf5"
typography:
  sans:
    fontFamily: "\"Inter\", -apple-system, BlinkMacSystemFont, \"SF Pro Text\", \"Segoe UI\", Roboto, Helvetica, Arial, sans-serif"
    fontSize: "0.9375rem"
    fontWeight: 400
    lineHeight: 1.45
  mono:
    fontFamily: "ui-monospace, SFMono-Regular, Menlo, Consolas, \"Liberation Mono\", monospace"
    fontSize: "0.75rem"
    fontWeight: 600
rounded:
  sm: "8px"
  md: "16px"
  lg: "24px"
  card: "16px"
  panel: "20px"
  window: "24px"
  pill: "9999px"
spacing:
  xs: "4px"
  sm: "8px"
  md: "16px"
  lg: "24px"
components:
  button-primary:
    backgroundColor: "{colors.accent}"
    textColor: "{colors.surface}"
    rounded: "{rounded.pill}"
    padding: "8px 20px"
  button-sos:
    backgroundColor: "{colors.danger}"
    textColor: "{colors.surface}"
    rounded: "{rounded.pill}"
    padding: "8px 20px"
---

# RESCUEGRID Design System

## Overview
RESCUEGRID uses an Apple HIG and Meta-inspired light operational interface built for two environments: a mobile-first iOS inset-grouped Victim SOS Intake Portal (`/`) and a split-pane master-detail Coordinator Command Workspace (`/dashboard`). All assets are served locally from ESP32 LittleFS with zero external CDNs.

## Colors
- **Neutrals:** `#f2f2f7` grouped canvas, `#ffffff` primary elevated surface, `#f5f6f8` secondary track/well, `rgba(15, 23, 42, 0.09)` hairline dividers.
- **Single Coordinator Accent:** `#0866ff` (soft selection tint `#e7f3ff`, hover `#0051d4`) used strictly for active rail navigation, focus rings, links, and primary coordinator actions.
- **Semantic Status Only:** `#dc2626` for P0 Critical, immediate danger, and SOS submission; `#d97706` for P1 High and unverified/duplicate alerts; `#16a34a` for resolved incidents, available teams, and active local node status.

## Typography
- Inter (Meta Horizon OS typeface, bundled locally in `data/fonts/`) across headings, labels, controls, and copy, with the native system stack (`SF Pro Text` / `Segoe UI` / `Roboto`) as fallback. Hierarchy is weight-led: 600 for titles and section headers, 500 for controls and field labels, 400 for body copy.
- Monospace (`tabular-nums`) reserved strictly for incident IDs (`INC-0001`), IP addresses (`192.168.4.1`), flash/heap metrics, and elapsed boot offsets (`+02m 05s`).
- Copy uses commas, colons, and parentheses instead of em-dashes.

## Layout
- **Victim SOS Portal (`/`):** Sticky translucent header (`var(--surface-translucent)` with `backdrop-filter: blur(20px)`), single centered `560px` column of inset-grouped white sections, full-width pill `Send SOS request` button closing the form (kept inside the form so Enter-to-submit keeps working on every engine; a sticky CTA would require moving the submit button outside the form and breaking implicit submission), and node status footer.
- **Coordinator Workspace (`/dashboard`):** Desktop `248px` left navigation rail (with live unit status and ESP32 LittleFS/boot telemetry) paired with a unified top filter toolbar, a `1px` hairline-separated operational summary strip, and a `44% / 56%` split master-detail pane (collapsing to push navigation on `< 1024px`).

## Elevation & Depth
- Content layers use `1px` hairlines (`var(--hairline)`) and background value contrast (`#f2f2f7` vs `#ffffff`) instead of drop shadows or thick left borders.
- Shadows are reserved strictly for active segmented control thumbs (`var(--shadow-thumb)`), `<dialog>` modals, and transient toasts (`var(--shadow-popover)`).
- Backdrop blur is used only on the sticky SOS header (floating bar over scrolling content, blur 20px). Full-window blur is never applied: it costs GPU on the low-end phones victims carry.
- Light-only by product direction: victims and coordinators work in daylight field conditions, so there is no dark-mode mapping (`color-scheme: light`, no `prefers-color-scheme` blocks). Do not reintroduce one without an explicit product decision.
- Typeface is Inter (the Meta Horizon OS typeface per Meta's typography guidance), bundled locally as static latin woff2 instances in `data/fonts/` (400/500/600, OFL) and declared with `@font-face` in `app.css`. The system stack after Inter is fallback only. No external font requests at runtime.

## Shapes (Horizon tiers mapped to this vanilla system)
- Window shell = app shell / SOS column on `--surface-window`; Panel (`.panel`) = `20px` (`--radius-panel`); Card (`.inset-group`, `.notice`, `.toast`) = `16px` (`--radius-card`); Window dialog = `24px` (`--radius-window`); small tiles (brand mark, radio icons, severity tags) = `8px` (`--radius-sm`, aliased `--radius-md: 16px`, `--radius-lg: 24px`).
- Controls are pills: buttons, inputs, selects, segmented wells, rail links, and the headcount stepper use `--radius-pill`. Queue rows stay full-bleed hairline rows, not cards.
- Danger red (`#dc2626`) is status-only: SOS CTA, P0, immediate danger, errors, brand mark. Selection (checked radio, chips) uses the single blue accent on both pages. The immediate-danger switch is the one deliberate danger exception because it reports danger state, not selection.

## Components
- **Apple/Meta Segmented Control (`.segmented`):** Compact filter strip for queue status (`Active`, `P0`, `Unverified`, `Duplicates`, `Resolved`, `All`) and audit event filtering.
- **Hairline Queue Rows (`.queue-row`):** Full-width selectable rows separated by `1px` bottom borders with severity tag, ID, timestamp, location, and compact status flags.
- **Persistent Inspector (`.inspector`):** 5-step lifecycle stepper (horizontal on `>= 640px`, vertical on `< 640px`), inline responder assignment and status transition controls, priority reasoning list, duplicate links, and audit timeline.
- **iOS Inset Group (`.inset-group`):** Hairline-divided mobile form container with circular radio indicators, pill headcount stepper, wrap vulnerability chips, and iOS switch.

## Do's and Don'ts
- **Do** use inline controls inside the inspector for routine triage (verify, assign, advance status) and reserve `<dialog>` confirmations for duplicate merges and for marking an incident resolved.
- **Do** keep exactly one primary button per view or inspector state: the lifecycle advance in the inspector, the SOS send on the victim page, the confirm action inside each dialog. Assign and link-duplicate are secondary.
- **Do** keep polling from destroying work: the inspector must not rebuild while focus is inside it or the operational note differs from the saved value, and queue/inspector scroll positions are preserved across rebuilds.
- **Do** use sentence case and one verb per action through its flow ("Send SOS request" / "Sending SOS…"). Victim-facing copy never shows boot epochs, client tokens, or ESP32 internals.
- **Do** keep every interactive target at least 40px tall on fine pointers and 44px on coarse pointers.
- **Do** keep all CSS tokens centralized in `data/css/app.css` and keep total `data/` size small for ESP32 LittleFS.
- **Don't** add 4-box KPI hero grids, `border-left: 4px` card tabs, stacked rounded cards inside cards, emoji icons, or external CDN imports.
