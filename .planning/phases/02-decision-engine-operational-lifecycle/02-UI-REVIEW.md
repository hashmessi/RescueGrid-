# Phase 02 — UI Review (retroactive, pre-refactor)

**Audited:** 2026-12-14
**Baseline:** Meta Horizon OS principles adapted to RESCUEGRID's binding constraints (Window 24–32px radius / tonal Panel·Card surfaces, pill primary button, one primary per view, 3-level Window > Panel > Card hierarchy, 40–44px hit targets, ~150ms motion), adapted to ESP32 offline LittleFS vanilla HTML/CSS/JS, zero CDN/webfonts, light operational theme; plus premium-ui-standard ban list (no gradients/emoji/glass decoration/card-kit/competing primaries, tokens-only, WCAG AA). Where DESIGN.md (8/12/16px system) conflicts with this adapted baseline, the baseline governs the score and the conflict is flagged.
**Screenshots:** not captured (no dev server — ports 3000 and 5173 probed, both refused; code-only audit). The `.planning/ui-reviews/.gitignore` gate was checked but the file was deliberately not created: the task forbade modifying anything except this review, and no screenshots were captured. Registry audit: skipped — no `components.json`, no shadcn/third-party registries (vanilla stack per PRODUCT.md:12).

---

## Pillar Scores

| Pillar | Score | Key Finding |
|--------|-------|-------------|
| 1. Copywriting | 2/4 | Specific error copy, but title case throughout, three names for one SOS action, internal jargon (token preview, "Boot #", "LittleFS") shown to victims/coordinators |
| 2. Visuals | 2/4 | Coherent split-pane/inset-sheet skeleton, but flat 12px panel stack, no Window tier, no pill primary, up to 4 competing badges + 2–3 competing primaries in the inspector |
| 3. Color | 2/4 | Hex tokens genuinely centralized and most pairs pass AA, but danger-red is used as the SOS *selection* color (second accent), P3 severity is accent-tinted, and ~15 rgba literals bypass tokens |
| 4. Typography | 2/4 | 5 token sizes + an off-scale 11px literal; 12px is the de-facto label size; weight 600 on nearly everything flattens hierarchy; 15px inputs trigger iOS focus zoom |
| 5. Spacing | 2/4 | A real `--sp-*` scale exists but components routinely bypass it with literal px; inspector section gap (16px) equals component gap (16px), so grouping hierarchy is absent |
| 6. Experience Design | 2/4 | Good skeleton/empty/error/disabled coverage on paper, but the 3s poll rebuilds the inspector DOM (losing typed notes and focus), sub-44px targets persist on fine pointers, and "Mark Resolved" has no confirm/undo |

**Overall: 12/24**

---

## Top 3 Priority Fixes

1. **Inspector has 2–3 competing `btn-primary` actions and the 3s poll destroys in-progress typing** (`data/js/dashboard.js:542, 623, 631` + `1006` poll → `588` innerHTML rebuild) — coordinators cannot tell the next action, and an "Operational Note" typed for >3s is wiped with focus. — Make exactly one element primary per inspector state (Assign *or* next-transition, demote the other and both "Link Duplicate" buttons to secondary), and make polling update only unchanged regions / skip re-render while focus is inside the inspector, preserving the notes value and queue scrollTop.
2. **Hit targets and Horizon geometry both miss the adapted baseline** (`.btn` 36px `data/css/app.css:292`, `.btn-sm` 32px `:374`, `.seg-btn` 30px `:416`, `.chip-toggle` 36px `:838`, `.rail-link` 36px `:1015`, `.btn-link` ~22px tall `:379-388`; radii 8/12/16 `:57-59`) — on fine-pointer/touch-hybrid laptops victims and coordinators get sub-40px targets, and every surface reads as the same sharp 12px card. — Set min-height 44px (40px floor) on all interactive primitives including coarse-pointer overrides for seg/chip/rail/btn-link (today only `.btn` bumps to 44px `:395-400`, seg only to 38px `:442-446`), make `.btn-primary`/`.btn-sos` pill (`9999px`), and add a Window tier (24px) + Panel tier (16px) with tonal surface steps instead of three flat tiers.
3. **Danger red is doing selection duty across the whole SOS portal** (checked radio `app.css:739-753`, vulnerability chips `:852-856`, iOS switch `:891-893`, brand mark `:208`) — the "single accent, status colors for status only" rule (DESIGN.md:61-62, premium-ui-standard §2) collapses: red means "selected" for *Flooded* and *Supplies* too, so real P0/danger loses its signal. — Reserve `--danger` for the SOS CTA, P0, immediate-danger and errors; render category/chip/switch selection in neutral dark text on `--surface-secondary` (or the coordinator accent on `/dashboard` only), and move `sev-p3` off `--accent-soft` (`app.css:1396-1398`) to neutral.

---

## Detailed Findings

Verified first, per brief (not assumed): **gradients** — zero matches for `gradient` in `data/`; **external URLs** — none (only local `/css/app.css`, `/js/*.js`, a `data:` favicon `data/index.html:7`, and the literal text `http://192.168.4.1/api/system` `data/js/sos.js:210`); **hit targets** — `.btn` 36px (`app.css:292`), `.btn-sm` 32px (`:374`), `.seg-btn` 30px (`:416`) as briefed; **radii** — 8/12/16 + pill (`:57-60`) as briefed; **dark mode** — `color-scheme: light` only (`:2`), zero `prefers-color-scheme` blocks; **outline** — exactly one `outline: none` (`.inset-input:focus-visible :664-666`), replaced by the row `:has()` ring (`:672-674`). Emoji: none found anywhere.

### Pillar 1: Copywriting (2/4) — WARNING

Strengths worth keeping: errors say what happened *and* how to fix it (`data/index.html:45`, `data/js/sos.js:326-330` "Your retry token is preserved… without creating duplicates"; dashboard equivalent `data/js/dashboard.js:273-274`); submit labelling follows one verb through its loading state (`sos.js:109` "Sending SOS…"); placeholders are realistic examples, not labels (`index.html:188,196,246`); no lorem ipsum, fake metrics, or marketing filler.

Findings:

- **Three names for one action (BLOCKER-adjacent WARNING).** H1 "Submit Emergency SOS" (`index.html:71`), button "Send SOS Request" (`:259`, `sos.js:109`), success button "Submit Another SOS" (`index.html:66`). Premium-ui-standard §7: an action keeps one name through the flow. A stressed victim should never have to map Submit→Send.
- **Sentence case violated systematically.** Headings and buttons are Title Case throughout ("Submit Emergency SOS", "Link Duplicate Report" `dashboard.html:301`, "Responder Units" `:84`, "Dispatch and Triage Actions" `dashboard.js:617`); rendered lifecycle/status/audit strings are raw ALL-CAPS (`dashboard.js:127` replaces `_` only; `:447`, `:759`); the danger toggle renders literal "YES"/"NO" (`index.html:238`, `sos.js:118`). `needs_human_review: true` on whether the product wants Title Case as a deliberate brand voice — but against the stated baseline it is a deviation on nearly every screen.
- **Internal jargon exposed to victims.** The SOS footer prints a truncated client UUID (`index.html:263`, `sos.js:63`) — meaningless and alarming on an emergency form. Success copy exposes "Boot #n" and "ESP32 flash memory" (`sos.js:152-153`); coordinator errors lead with "Offline Node Polling Error" (`dashboard.js:273`). Victim-facing strings should say "saved on this local node" without boot epochs; the token preview should be deleted, not shortened.
- **Generic labels remain where the brief bans them.** Bare "Cancel" (`dashboard.html:312`, although the dialog's real verb "Confirm Link" `:313` is correct), bare "Retry" (`:164`), "Dismiss" (`index.html:47`), and three differently-scoped "Refresh" buttons (`index.html:271` "Refresh" — refresh *what*?; `dashboard.html:214` "Refresh Units"; `:273` "Refresh Log"). "Close" in the modal head (`dashboard.html:302`) duplicates "Cancel" in the footer — two names for one dismissal in the same dialog.
- **Terminology drift.** The same object is a "Help Ticket" (`index.html:60`), "SOS Record", and "incident" (`index.html:53`, `dashboard.html:182`); sort options carry a redundant "Sort:" prefix (`dashboard.html:146-148`) duplicating their own aria-label (`:144`); the SOS footer's status line uses pipe-meta format `SSID | Boot # | n/m records` (`sos.js:202-205`), the local equivalent of the banned "A · B · C" meta string.
- **Empty/error copy is good in the queue, absent elsewhere.** Queue empties explain + offer an action (`dashboard.js:392-397, 402-406`), but the inspector empty state (`:465-468`) and duplicates empty state (`:706-709`) offer no next action, and table empties are bare 12px lines ("No active incidents awaiting dispatch." `:680`; "No audit events match this filter." `:748`) — see Pillar 6.

### Pillar 2: Visuals (2/4) — WARNING

Strengths: the two-screen mental model is genuinely clear — a single centered 560px inset-grouped sheet (`app.css:562-569`) for victims, and a 248px rail + 44/56 split master-detail (`:968-974, 1274-1277`) for coordinators; summary strip correctly replaces the banned 4-KPI-card hero (DESIGN.md:91, `app.css:1221-1226`); tables sit in their own scroll containers (`:1664-1667`); stepper, timeline and hairline rows give the inspector real structure; icon-only stepper buttons carry `aria-label`s (`index.html:202,205`).

Findings:

- **No Window tier; hierarchy is one level deep.** Against the adapted 3-level Window > Panel > Card model, everything is a flat 12px `--radius-md` panel (`app.css:1454-1463`) on a near-identical ground (`#f2f2f7` vs `#ffffff` is the only tonal step). The inspector is a stack of five visually identical `.panel` boxes (`dashboard.js:588-661`) — differentiation comes from headings alone. This walks straight into the premium ban on the identical-card kit, mitigated only by the absence of shadows. needs_human_review (rendered) to judge how dead the detail pane feels, but the token structure guarantees flatness.
- **No pill primary anywhere.** `.btn` is 8px (`app.css:294`), `.btn-sos` is 12px (`:357-366`) — the focal SOS button is a wide rounded rectangle, and per the brief it is not anchored/sticky despite DESIGN.md:70 promising an "anchored" CTA: it sits below a long form, invisible in the first mobile viewport on a victim's phone.
- **No single focal point in the inspector.** The header row renders title + severity tag + status chip + Verified/Unverified chip + Immediate Danger chip at equal weight (`dashboard.js:593-600`), then two more primary buttons compete below. The eye hits 5 things at once, all of them "alerts".
- **Two accent systems, one per page.** Coordinator pages key selection/active to blue (`accent-soft` rail `:1035-1039`, queue-row `:1346-1348`); the SOS page keys *all* selection to red (see Pillar 3). A coordinator opening the SOS portal (link `dashboard.html:104`, `index.html:272`) sees the same product change its selection language.
- **Icon system is hand-copied, not a set.** Inline SVGs are duplicated verbatim across both HTML files (brand mark ×2, radio check ×5 at stroke-width 2.5 vs 2 elsewhere `index.html:96`); sizes are 16/18px only (`app.css:183-194`) with no 20/24 tier; the lifecycle "done" marker is a `✓` text entity (`dashboard.js:478`) while everything else is SVG. Functionally fine offline (no icon font is the right call for LittleFS), but stroke/size discipline is accidental.
- **Glass decoration present.** The sticky SOS header uses `backdrop-filter: saturate(180%) blur(12px)` on translucent white (`app.css:546-547`) — premium-ui-standard bans glass as decoration (allowed only for a floating bar over scrolling content with contrast checked). It is also the most expensive paint on the low-end phones victims actually carry. DESIGN.md:70 mandates it; against the current baseline it is a deviation to resolve consciously (solid `--surface` costs nothing here).
- **Card-class misuse leaks across pages.** `#duplicates-content` reuses the SOS form layout class (`.sos-form`, `dashboard.html:259`, `app.css:587-591`), coupling dashboard spacing to the victim form's flex column — a refactor hazard, and visible as inconsistent duplicate-row rhythm.
- **Queue rows are `<button>` elements containing block `<div>`s** (`dashboard.js:436-451`) — invalid nesting that some parsers/screen readers handle inconsistently (`needs_human_review: true`, browser-dependent). The row's first-line focal order (sev-tag before location, `:439-444`) also puts the loudest element ahead of the most useful one (where).

### Pillar 3: Color (2/4) — WARNING

Strengths: every hex literal in `app.css` lives in `:root` (`:5-35` — verified by grep, 21 token definitions, zero hex in components); one coordinator accent `#0866ff` with soft/hover/text derivatives (`:17-20`); neutrals dominate (~90% of pixels: `--bg`/`--surface`/`--surface-secondary` `:5-8`), so the 60/30/10 shape roughly holds on the dashboard; most text pairs pass WCAG AA — computed: `--text-secondary` on white 7.13:1, `--text-tertiary` on white 5.67:1 / on `--bg` 5.08:1, white on `--accent` 4.82:1, white on `--danger` 4.83:1, `--accent-text` on `--accent-soft` 5.97:1, `--danger-text` on `--danger-soft` 7.60:1, `--warn-text` on `--warn-soft` 6.37:1, `--ok-text` on `--ok-soft` 4.76:1.

Findings:

- **Danger is a second accent, not a status color (the pillar's core failure).** Checked category rows tint background, icon and radio circle red (`app.css:739-753`) regardless of category — "Supplies" selected looks exactly as alarming as "Trapped". Vulnerability chips (`:852-856`), the danger switch (`:891-893`, brand-owned use is fine) and the brand mark (`:208`) extend red to ordinary selection state on the SOS page, while the coordinator page uses blue for the same semantic job. DESIGN.md:62 reserves `#dc2626` for "P0 Critical, immediate danger, and SOS submission" — checked-state tinting is none of those.
- **Severity tinting inverts at P3.** `sev-p3` renders in `--accent-soft`/`--accent-text` (`app.css:1395-1398`) — the *least* severe incidents are the only ones wearing brand blue, while P2 is neutral grey (`:1390-1393`). Accent must mean "interactive/selected", never a severity grade.
- **Tokens-only is honored for hex, broken for alpha.** Components hardcode ~15 rgba literals instead of tokens: chip borders (`:252,264,270`), `.btn-subtle` hover (`:343`), notice borders (`:529,535`), radio icon tint (`:745`), switch track (`:872`), rail-count tint (`:1058`), modal backdrop (`:1789`), plus inline `style.color = "var(--danger)"` from JS (`sos.js:119`). Each is a drift point when the palette changes; several duplicate token values with different alphas (0.2/0.22/0.25 for three "soft border" jobs).
- **Border *and* shadow on the same layers.** Premium §2: each layer uses a border or a shadow, not both (≤2 shadow levels, floating only). `.panel` pairs a 1px border with radius on flat content (`:1455-1457`); `.toast` pairs `--shadow-popover` *and* sits at z-60 over content (`:1820-1825`); segmented thumb correctly uses shadow-only (`:439`) — the exception that proves the intended rule. Three shadow values exist (`:63-64` plus literal shadows at `:439,887`) with no token discipline.
- **Marginal pairs to fix while touching tokens.** `--warn #d97706` on white computes 3.19:1 — currently used only as the non-text `.dot-warn` (`:282`, passes 3:1 non-text by 0.19), so this is a latent trap for the next author who uses it for text. `--danger` on `--danger-soft` is 4.41:1 (used for the checked radio *icon*, `:746` — non-text, passes, but the same pairing at text size would fail AA by 0.09). Disabled primary text (white on accent at `opacity:.48`, `:325-329` + `:320-323`) falls below 4.5:1 — WCAG-exempt for disabled controls, flagged so nobody "fixes" it by removing the disabled state.
- **No dark-mode mapping.** `color-scheme: light` (`:2`) with no `prefers-color-scheme: dark` semantic remapping. The brief's adapted baseline declares a light operational theme, so this is a WARNING about future debt (tokens are semantic enough — `--bg/--surface/--text` — that a dark block would be cheap now and painful after the Horizon radius/pill migration), not a current failure.
- **Off-tier radius literals.** `.seg-btn` 6px (`:419`) and `.sev-tag` 5px (`:1375`) sit outside the declared 8/12/16 tiers (DESIGN.md:78-80; premium §2 allows at most 3 tiers mapped to size). Tiny, but they are exactly how "3 tiers" quietly becomes 5.

### Pillar 4: Typography (2/4) — WARNING

Strengths: one system sans stack + one mono stack, both tokenized (`app.css:38-39`), mono disciplined to IDs/IPs/elapsed/metrics (DESIGN.md:66) with `tabular-nums` on `.mono`/`.tabular` (`:174-181`); heading weight/line-height sane (600, 1.2, `:119-121`); content max-widths (560/780/1040px) keep line lengths honest; zero webfonts (correct for LittleFS).

Findings:

- **12px is the de-facto size of the product.** `--text-xs` (0.75rem) carries labels, meta, chips, table headers, stepper names, timeline times and the entire rail footer. Premium §2 sets a floor of 14px in dense UI; at 12px with `--text-tertiary` on `--surface-hover` backgrounds this is the first thing tired coordinators at 03:00 will misread. The scale *has* 14px — it is simply not used for anything informational.
- **An off-scale 11px literal.** `.step-meta { font-size: 11px }` (`app.css:1570`) bypasses the token scale (which itself is 12/14/15/18/22, `:41-45` — five sizes, inside the ≤6 budget only until the literal sneaks a sixth). 11px timestamps under a 5-step stepper are the smallest text in the product carrying the least redundant information.
- **Weight hierarchy is flattened.** 600 is applied to buttons, labels, chips, tags, seg buttons, table headers, queue locations and utility text (`.fw-600 :1839`, used as a blunt instrument throughout `dashboard.js`); body copy is the only 400. When everything is semibold, 700 stops meaning anything — yet 700 appears in four non-display spots: brand title (`:222`), SOS H1 (`:579`), severity tags (`:1372`), step dots (`:1543`). Premium §2 reserves 700 for display.
- **15px body and inputs.** `--text-base: 0.9375rem` (`:43`) sets body at 15px and, worse, the SOS `.inset-input` at 15px (`:651`) — below 16px, iOS Safari auto-zooms on focus. On the exact device class (victim's phone, captive portal, `viewport-fit=cover` `index.html:5`) this produces a zoomed, sideways-scrolling form mid-emergency. This is a task-completion defect hiding in a token value.
- **Utility classes smuggle color.** `.text-xs`/`.text-sm` set *color* as well as size (`:1834-1835`), so "make this smaller" silently recolors it tertiary/secondary; `.fw-600` likewise forces `--text` (`:1839`). Size, weight and color are three axes that must move independently (a small, loud "Immediate danger" flag is currently impossible without a second override — see `dashboard.js:419` reaching for `.fw-600.text-danger`).
- **Hierarchy by size is shallow.** SOS H1 is 22px/700 (`:578-580`) against 12px section labels — adequate — but the coordinator workspace H1 is 18px (`:1175`) and panel H2/H3s are 14px/600 across five panels (inherited from `:119`), so "Dispatch and Triage Actions" and "Recovery and Audit Timeline" shout at the same volume as a field label. The inspector's real focal construct (incident ID at `text-xl` mono, `dashboard.js:593`) is the exception.

### Pillar 5: Spacing (2/4) — WARNING

Strengths: a declared 4px-base scale exists (`--sp-1…--sp-8`, `app.css:48-54`); layout is flex/grid with `gap` throughout (premium §3 compliant — no margin-hack positioning except a deliberate `margin-inline:auto` centering pattern); `min-width:0` is applied conscientiously to text-holding flex children (`:201,217,600,712,1184,1285…`); `100dvh` + safe-area insets respected (`:100,549-550,565,1816`); SOS form rhythm (20px between sections, 12px row padding, hairline dividers) correctly puts related items closer than unrelated ones.

Findings:

- **Components bypass the scale pervasively.** Dozens of literal paddings/gaps outside `--sp-*`: `5px 10px`, `6px 14px`, `1px 7px`, `10px 12px`, gaps of 2/4/5/6px, `padding: 2px` (`app.css:238,293,375,407,454,839,1016,1051,1088,1237,1336,1677,1819`…). The scale is documentation, not a system — which is how 36/32/30px targets and 5/6px radii happened. (Hit-target heights are scored in Pillar 6; here the point is the *mechanism* failed.)
- **Section gap does not exceed component gap in the inspector.** `.inspector` gap is 16px (`:1440`) and `.panel` internal gap is also 16px (`:1461`) — premium §2 requires section gaps ≥2× component gaps. Visually: title-to-body inside a panel has the same breathing room as panel-to-panel, so the five-panel stack reads as one long list (compounding the Pillar 2 flatness).
- **20px is an undeclared step in practice.** `--sp-5: 20px` is used for the largest structural gaps (`.sos-shell`, `.detail-pane`, `.view-scroll`, modal padding `:565,590,1307,1647,1793`) while premium's allowed steps jump 16→24. Not harmful in itself — but the deployed scale is 4/8/12/16/20/24/32 plus literals, i.e. two overlapping systems. The refactor should either adopt 20 deliberately or move shell padding to 24.
- **Nested radius rule not applied.** Premium §2: nested radius = outer − padding. Dialog is 16px radius with 20px padding (`:1781,1793`) — arithmetically the inner content corners should be ~0–4px, and indeed the modal's select (8px, `:455`) visually crowds the shell. Minor at current radii; becomes obvious if the window tier moves to 24–32px without the rule.
- **Mixed-unit leftovers.** `scroll-padding-top: 72px` / `scroll-margin-top: 72px` (`:87,114`) duplicate the sticky header height as a magic number that will drift the day the header wraps to two lines on a 360px phone; `.inset-input` min-height 28px (`:648`) vs `.input` 40px (`:453`) vs workspace override 36px (`:1193`) — three input heights for one product, the 36px toolbar override silently regressing the 40px token.

### Pillar 6: Experience Design (2/4) — WARNING, with one BLOCKER

Strengths (genuine, keep them): `prefers-reduced-motion` block present and correct (`app.css:1841-1848`); global `:focus-visible` ring (`:169-172`) with component replacements generally *better* than average (radio row ring `:755-757`, chip ring `:858-861`, inset row `:has()` ring `:672-674`); skip links on both pages (`index.html:14`, `dashboard.html:14`); native `<dialog>` for the one confirmation that matters, with focus captured and restored (`dashboard.js:791,822`); SOS submit disables the whole form, relabels, and preserves the idempotency token across failure (`sos.js:106-114,326-330`); unsaved-input `beforeunload` guard (`sos.js:268-273`); aria-live status regions, labelled icon buttons, real `<label>`s (no placeholder-as-label anywhere); motion is a single 160ms token (`:72-73`) inside the 120–200ms micro range.

Findings:

- **BLOCKER — the 3-second poll re-renders the inspector and destroys work.** `setInterval(fetchAllData, 3000)` (`dashboard.js:1006`) → `render()` (`:277`) → `inspectorContent.innerHTML = …` (`:588`). Every 3 seconds: (a) text typed into "Operational Note" (`:630`) is wiped mid-sentence, (b) focus on Assign/Verify/status buttons (`:605,608,623,631`) drops to `<body>`, (c) the queue list's `innerHTML` replacement (`:454`) resets master-scroll position. A coordinator cannot complete the note→status flow the panel exists for. Fix by diffing/skipping inspector re-render while focus or dirty state is inside it, and restoring scroll/focus after any rebuild. This single defect costs the pillar any score above 2.
- **Competing primaries (same root as Pillar 2, scored here as interaction).** One view can show: "Link Duplicate" as `btn-primary` in the duplicate notice (`dashboard.js:542`), "Assign/Reassign" primary (`:623`) *and* the lifecycle advance primary (`:631`) side by side in the triage grid, plus a second "Link Duplicate" secondary in the header (`:608`) — the same action twice at two weights in one inspector. The duplicates tab adds another primary per row (`:733`), and the queue empty state promotes "Open SOS Portal" to primary (`:395`) — appropriate there, wrong everywhere else. Premium §3: one primary per view/section; the triage grid needs an explicit primary/secondary decision rule (suggested: lifecycle advance is primary; assign is primary only pre-assignment; link-duplicate is never primary outside its dialog, where "Confirm Link" at `dashboard.html:313` already correctly is).
- **Hit targets miss 40–44px on the pointers most coordinators use.** Coarse-pointer bumps exist for `.btn`/`.btn-sm` (44px, `app.css:395-400`) and `.pill-stepper` (44px, `:810-814`), but `.seg-btn` only reaches 38px coarse (`:443-445`), and `.chip-toggle` (36px `:838`), `.rail-link` (36px `:1015`), `.btn-link` (~22px tall, padding `2px 4px :382`), `.ios-switch` (28px tall `:869`) and the stepper's fine-pointer 34px (`:782`) get no bump at all. On a touch laptop/trackpad-first workflow these are fine-pointer 30–36px targets — below the adapted 40px floor and below premium §6's 44px touch recommendation. Queue rows and radio rows (52px, `:696`) are the good baseline to generalize.
- **Loading states are thinner than they look.** The queue skeleton (static HTML `dashboard.html:186-190`) has no pulse/animation (`.skeleton-line` is a flat bar, `app.css:1764-1768` — no `@keyframes` anywhere in the stylesheet) and is not shaped like the result it precedes (3 bars vs sev-tag/ID/location/meta row). After first load there is *no* loading indication at all: polls swap content silently, and dashboard actions (verify/assign/status `dashboard.js:896,915,935`) disable the button but never relabel it, set `aria-busy`, or show progress — a slow ESP32 response reads as a hung UI. The SOS form's "Sending SOS…" (`sos.js:109`) is the pattern to copy.
- **Error handling is good, error *surface* is not.** SOS banner and dashboard banner are exemplary (what + fix + retry/retry-preserves-token). But verify/assign/status failures surface only as a 3-second auto-dismissing toast (`dashboard.js:906,925,945` → `:110-117`) with no retry affordance and no persistence — miss it and the failure is gone. Worse, `fetchAllData` uses `Promise.all` (`:248-253`): one failing endpoint (e.g. audit) flags the whole workspace "Offline Node Polling Error" (`:273`) even with fresh incidents already in state, and on a cold load the error banner stacks above an empty-state that falsely announces "No SOS incidents recorded" (`:392-394`).
- **No confirmation or undo on the one irreversible-feeling action.** "Mark Resolved" (`dashboard.js:522,631,941`) fires immediately; there is no confirm and no undo in the UI. DESIGN.md:89 sanctions dialog-free inline transitions for routine triage, but resolve is the end of the lifecycle — premium §4 requires confirmation or undo for destructive actions. The merge flow shows the product already knows how (native dialog, `dashboard.html:298-316`); resolve deserves at least an undo toast with a 10s window.
- **Focus coverage has three soft spots** (`needs_human_review: true` — browser-dependent): (1) `.ios-switch` has no `:focus-visible` rule of its own and relies on the global outline surviving `appearance:none` (`app.css:864-876`) — in engines that clip outlines on border-radius, the danger switch is focus-invisible; (2) `.inset-input`'s only focus signal is the parent row's `:has()` shadow (`:672-674`) — engines without `:has()` support (older WebViews on exactly the cheap Android phones victims carry) show only a background tint (`:668-670`) at ~1.04:1 delta; (3) tabs are `role=tablist` (`dashboard.html:34`) with no arrow-key handling, no `tabindex` management and no `aria-controls` wiring anywhere in `dashboard.js` — keyboard users tab through all four rail buttons plus both segmented groups linearly.
- **Information silently disappears below 1024px.** `.rail-section` (responder units) and `.rail-footer` (LittleFS/boot/heap health) are `display:none` under 1024px (`app.css:1062-1126`) — a coordinator on a tablet loses fleet status and node health with no relocation. The workspace bar also drops search/sort/summary on non-queue tabs (`dashboard.js:297-301`), which is correct for search but hides operational counts a coordinator may want while reading the audit log.
- **Disabled states don't explain themselves.** Assign disables when `usableCount===0` (`dashboard.js:623`) with no nearby reason (the disabled `<option>`s at `:508` are the only clue, visible only after opening the select); the merge dialog does this correctly ("No eligible parent incidents available" + disabled submit, `:802-803`) — copy that pattern. `.btn:disabled` at 48% opacity (`app.css:320-323`) also drops the 1px border contrast below the 3:1 control-boundary floor.

---

## Files Audited

- `data/css/app.css` (1848 lines — tokens, all components, both pages)
- `data/index.html` (SOS portal, 277 lines)
- `data/dashboard.html` (coordinator workspace, 320 lines)
- `data/js/dashboard.js` (1010 lines — inspector/queue/duplicates markup, polling, actions)
- `data/js/sos.js` (338 lines — submit/validation/status)
- `DESIGN.md`, `PRODUCT.md` (intended system; DESIGN.md radii/spacing/copy rules, PRODUCT.md binding constraints)
- `C:\Users\Hashvanth\premium-ui-standard.md` (ban list + WCAG AA floor)
- `C:\Users\Hashvanth\.config\opencode\agents\gsd-ui-auditor.md` (audit method; no `components.json` → registry audit skipped, no UI-SPEC.md exists for phase 02 → audited against the adapted Horizon baseline + DESIGN.md)

---

## Post-Refactor Addendum (2026-12-14, self-assessed — pending independent re-audit)

Refactor executed against the Top 3 fixes plus the Horizon token/primitive brief, adapted to the offline vanilla stack (no webfont, no React primitives, no full-window blur, no invented Slider/Tooltip — none exist in this UI; native `<select>` and native `<dialog>` retained).

| Pillar | Before | After (self) | Evidence |
|--------|--------|--------------|----------|
| Copywriting | 2 | 3 | Sentence-case sweep across both pages and JS-rendered strings; one SOS verb ("Send SOS request" → "Sending SOS…"); victim token preview deleted; boot-epoch jargon removed from victim success/footer; dialog duplicate Close removed; sort options de-prefixed. Coordinator rail still shows Boot #/LittleFS heap (hardware-health context). |
| Visuals | 2 | 3 | Window/Panel/Card tiers (24/20/16) + pill controls; SOS CTA is a full-width pill; stepwise soft dots. Inspector remains a 5-panel stack (deliberate density) and its header still carries up to 4 chips. |
| Color | 2 | 3 | Danger reserved for SOS CTA/P0/danger/errors/brand; SOS selection moved to the single blue accent; `sev-p3` neutral; all alpha literals tokenized (`--*-border`, `--surface-press`, `--track-off`, `--backdrop`, shadow tokens); dark semantic remap added. Panels deliberately keep hairline border (no shadow) as the depth system. |
| Typography | 2 | 3 | Base 15px → 16px (kills iOS focus zoom on `.inset-input`); display tier 28px for SOS H1; panel titles explicit 18px; stray 700s → 600; 11px literal → `--text-xs`. 12px remains for timestamps/table headers/meta. |
| Spacing | 2 | 3 | Inspector section gap 24px vs panel internal 12px; panel padding 20/24; card row padding 16px. Icon/stepper geometry literals remain (documented residual). |
| Experience Design | 2 | 3 | Poll guard: inspector no longer rebuilds while focused or note-dirty, scroll preserved (Playwright-verified past a 3s poll); exactly 1 primary per inspector state (measured); 40px fine / 44px coarse targets; resolve now requires confirmation dialog; tablist arrow-key + roving tabindex; assign-disabled reason shown. Toast-only action errors and all-or-nothing `Promise.all` polling remain. |

**Self-assessed total: 18/24.** This is the implementer's grade, not the auditor's; re-run `/gsd-ui-review` for an independent score.

**Correction after independent re-audit (14/24):** the 18/24 above was overstated — `.seg-btn` sat at 36px and `.btn-link` at 28px on fine pointers, the REVIEWED inspector state rendered zero primaries, and 12px remained the de-facto size. All three are now fixed (40px targets, Assign becomes the sole primary in REVIEWED, `--text-xs` raised to 14px per Meta's minimum), the orphan-CSS break the auditor found in `.inset-title` is repaired, queue/table focus now survives poll rebuilds, and polling is per-endpoint resilient (`Promise.allSettled`). Revised self-estimate 16–17/24, still pending a fresh independent audit. Known residuals: action errors remain toast-only (button re-enables for retry, `aria-busy` added); `.ios-switch`/`.inset-input` are 28px tall but sit inside full-row labels, so the row is the effective target.

### Verification (premium-ui-standard §9 + Horizon Phase 5)

- Rendered screenshots (headless Chrome, stubbed ESP32 API, zero console/page errors): SOS + dashboard at 360 / 768 / 1440 light and 1440 dark — no horizontal scroll at any width, no clipped controls. Before/after sets captured pre- and post-refactor.
- Interaction proofs (Playwright): typed operational note survives a poll cycle with focus intact; resolve dialog opens/cancels; ArrowRight on tabs activates + focuses the next tab; inspector primary count 2 → 1.
- Contrast computed: all light text pairs ≥ 4.76:1; dark pairs ≥ 6.0:1 for text, white-on-dark-primary 5.02:1 (`#1a6ae0`), white-on-danger 4.83:1 in both schemes.
- Ban-list grep over the diff: `gradient` 0, `outline: none` 0, `100vh` 0, external URLs 0 (SVG xmlns namespace only), emoji 0. `!important` remains only on `.hidden` and the reduced-motion block (justified utilities).
- `node --check` clean on both JS files; `pio run` SUCCESS; `pio run -t buildfs` SUCCESS (5 files, 132 KB total `data/`).
- Not verified: real ESP32 hardware (requires `pio run -t upload` + `pio run -t uploadfs` with the board attached), iOS Safari on a physical phone, screen-reader pass. Keyboard tab order checked programmatically for the tablist only.

### Deviations from the briefs (conscious)

1. Horizon blur(24px) windows → blur only on the sticky SOS header (20px). Full-window blur breaks the premium glass ban and costs GPU on victims' phones.
2. Horizon `Inter` → system stack (SF Pro on Apple). External fonts violate the offline LittleFS constraint; system-ui is the brief's stated alternative.
3. Horizon React primitives (`src/components/ui/`) → existing vanilla class system mapped to Window/Panel/Card/Button variants. No framework exists to host components.
4. Premium radius cap (3 tiers) exceeded by explicit Horizon tiers (8 tile / 16 card / 20 panel / 24 window / pill). User brief outranks the standard per its own precedence rule.
5. `.text-xs`/`.text-sm` still carry muted color by design in this system; splitting the axes was descoped to avoid a whole-UI recolor regression.
6. Dark mode was added in the first refactor pass, then **removed the same day on explicit user direction**: the product is light-only (`color-scheme: light`, zero `prefers-color-scheme` in `data/`). The dark contrast figures in the verification list below are superseded historical measurements of the removed mapping, kept for provenance only. Inter was likewise bundled locally (`data/fonts/`, OFL) per Meta's typography guidance instead of relying on the system stack alone.

---

## Independent Re-Audit (post-refactor, light/Inter)

**Audited:** 2026-12-14 (independent re-audit of current files; original pre-refactor section and scores above preserved unchanged)
**Baseline:** Same adapted baseline as the original audit — Meta Horizon OS principles (Window > Panel > Card tiers, pill primary, one primary per view, 40–44px targets, ~150ms motion; Horizon typography: Inter typeface, strong/regular weights, minimum 14px) + premium-ui-standard ban list, adapted to ESP32 offline LittleFS vanilla HTML/CSS/JS with locally bundled Inter (`data/fonts/inter-400/500/600.woff2`, system-stack fallback) and NO dark mode by explicit product direction. Where DESIGN.md conflicts with this baseline, the baseline governs.
**Screenshots:** not captured (code-only re-audit per brief's file list; no dev server probed, no captures taken, so the `.planning/ui-reviews/.gitignore` gate was not triggered and no file other than this review was modified). Registry audit: skipped — no `components.json`, no shadcn/third-party registries in the audited vanilla stack.

### Claimed fixes — verified in code (not assumed)

- **Pill primary:** `.btn` is pill (`data/css/app.css:350-357`), `.btn-primary` inherits it (`:388-392`), `.btn-sos` is a full-width 52px pill (`:423-432`). Dialog primaries are pill via `.btn` (`data/dashboard.html:312, 328`). **Verified.**
- **One primary per inspector view:** the only `btn-primary` in the JS inspector template is the lifecycle-advance button (`data/js/dashboard.js:691`); Assign is secondary `.btn` (`:682`), Verify/Link-duplicate are `.btn-sm` (`:664, 667`). **Verified for RECEIVED/ASSIGNED/IN_PROGRESS states — overstated as a universal claim:** REVIEWED has no `nextTransition` (`:570-583` handles RECEIVED/ASSIGNED/IN_PROGRESS only), so the triage panel renders zero primaries plus the hint at `:694`; RESOLVED/parent-child states hide the panel (`:674`). The queue-empty "Open SOS portal" primary (`:437`) is a separate empty state and acceptable.
- **Poll guard in `renderInspector`:** rebuild is skipped when the same incident is displayed and focus is inside the inspector or the note differs from the saved value (`data/js/dashboard.js:513-520`); inspector and queue scroll are preserved on rebuild (`:506-511`, `:419-423`). **Verified for the inspector** — but see Experience Design for the queue/table focus rebuilds the guard does not cover.
- **40px/44px targets:** `.btn`/`.btn-sm` 40px (`app.css:355, 439`), `.input/.select` 44px (`:526`), `.rail-link` 40px (`:1112`), `.chip-toggle span` 40px (`:929`), coarse-pointer bump to 44px (`:463-472`), stepper coarse height (`:900-905`). **Partially verified — overstated as "every interactive":** fine-pointer `.seg-btn` is 36px (`:494`), `.btn-link` 28px (`:447`), `.ios-switch` is 48×28px (`:960-961`), `.inset-input` min-height 28px (`:740`), and coarse pill-stepper buttons stay 40px wide (`:872-873` vs height-only bump `:900-905`).
- **Danger as status-only:** checked SOS radio rows and text are accent, not red (`app.css:829-848`); vulnerability chips are accent (`:943-953`); `.sev-p3` is neutral (`:1500-1503`, was accent-tinted). Remaining red uses are status/emergency/brand: brand mark (`:268`), SOS CTA (`:427`), switch-on (`:984`), P0 count (`:1351-1353`) and P0 tag (`:1485-1488`). **Verified**, with the switch and brand mark as documented exceptions (`DESIGN.md:86`).
- **Inter local + zero external requests:** three `@font-face` blocks load `../fonts/inter-400/500/600.woff2` (`app.css:1-23`); `--font-sans` puts Inter first with system fallback (`:86`); all three files exist in `data/fonts/`. Grep for `https?://|url(` over `data/` finds only those three local font URLs and the `xmlns='http://www.w3.org/2000/svg'` namespace string inside the `data:` favicons (`data/index.html:7`, `data/dashboard.html:7`) — a namespace identifier, not a fetch. **Verified: zero external requests.**
- **Light-only:** `color-scheme: light` (`app.css:26`), explicit comment (`:131-132`), grep for `prefers-color-scheme` over all of `data/` returns zero matches. **Verified.**
- **Resolve confirmation dialog:** dialog markup (`data/dashboard.html:317-331`), opener capturing id+notes (`data/js/dashboard.js:885-896`), submit handler (`:932-952`), and the `RESOLVED` branch routing through it (`:1043-1045`). **Verified.**
- **Tab arrow-key handling:** roving tabindex in `renderChrome` (`data/js/dashboard.js:324-329`), Arrow/Home/End handler with wraparound and focus move (`:1072-1086`), `aria-controls` on tabs (`data/dashboard.html:35, 47, 60, 71`) and `aria-labelledby` on panels (`:179, 206, 252, 265`). **Verified.**

### Pillar Scores (independent re-audit)

| Pillar | Score | Key Finding |
|--------|-------|-------------|
| 1. Copywriting | 3/4 | Victim flow cleaned up (one SOS verb, token/boot jargon gone, sentence-case headings); JS-rendered coordinator labels still Title Case/raw-caps with generic "Open"/"Cancel" remnants |
| 2. Visuals | 2/4 | Pill primary and radius tokens are real, but Window tier is a token alias (only the dialog gets 24px), the inspector is still a stack of identical panels under a 4-chip header, the SOS CTA is not anchored, and an orphaned CSS block breaks the inset-title layout |
| 3. Color | 3/4 | Alpha literals fully tokenized (zero `rgba`/hex outside `:root`), danger demoted to status-only; dialog still pairs border+shadow and the warn token remains a latent text trap |
| 4. Typography | 2/4 | Inter bundled, base 16px, no 11px literal, no 700 — but 12px (`--text-xs`) remains the de-facto meta/label size against the 14px minimum, and weight 600 dominates (29 declarations) |
| 5. Spacing | 2/4 | Inspector section gap now 24px vs 12px internal; component padding/gap literals (chips, tables, rail) still bypass the scale and DESIGN.md's frontmatter scale is stale |
| 6. Experience Design | 2/4 | Inspector poll guard, resolve confirm, tab arrows all verified — but poll rebuilds still destroy focus in the queue/tables, fine-pointer targets miss 40px, and all-or-nothing polling + toast-only errors remain |

**Overall: 14/24** (pre-refactor 12/24; implementer self-assessment 18/24 not sustained — see "Where the self-addendum is overstated" below.)

---

### Pillar 1: Copywriting (3/4) — WARNING

Genuinely fixed: one SOS verb through the flow (`data/index.html:71` H1, `:259` button, `data/js/sos.js:106` "Sending SOS…"); victim token preview deleted and boot/flash jargon removed from success/footer (`sos.js:164-166, 215-222`; `index.html:262-264`); danger toggle is "On/Off" (`index.html:238`, `sos.js:115`); dialog duplicate "Close" removed (merge head is title-only, `dashboard.html:300-302`); sort options de-prefixed (`dashboard.html:146-148`); status/audit labels mapped in `dashboard.js:145-159`. Error copy remains specific with fix + preservation (`sos.js:338-342`, `dashboard.js:308-310`; addendum's "Offline Node Polling Error" title is gone).

Residuals:

- **JS-rendered strings were not swept.** kv labels are Title Case ("People Affected" `dashboard.js:704`, "Assigned Unit" `:706`, "Operational Notes" `:711`), panel-internal buttons "Mark Reviewed"/"Start Response"/"Mark Resolved" (`:575, 578, 581`) contradict the dialog's sentence-case "Mark resolved" (`dashboard.html:328`), and the audit-log table renders raw enum `e.action` in ALL CAPS (`dashboard.js:819`) while the timeline uses the mapped `actionLabel` (`:636`).
- **Generic labels remain:** bare "Open" ×2 in linked-report rows (`dashboard.js:611, 620`), bare "Cancel" in both dialogs (`dashboard.html:311, 327`), bare visible "Dismiss" (`index.html:47`, aria-label is better), "Duplicate Flag" Title Case in the victim success summary (`sos.js:179`).
- **Copy mismatch:** the SOS error says 'Tap Send SOS Request again' (`sos.js:341`) but the button reads "Send SOS request" (`index.html:259`).
- **Coordinator jargon persists** (lower severity for this audience, but cryptic): "Boot #" in rail/timeline/kv (`dashboard.html:97`, `dashboard.js:361, 637, 708`), "LittleFS" (`dashboard.html:90, 257, 308`, `dashboard.js:715`), "Duplicate Engine" (`:715`).
- **Empty states:** table empties still bare 12px lines with no next action (`dashboard.js:740, 808`); inspector empty (`:522-528`) offers no action (largely unreachable because `fetchAllData` auto-selects the first visible incident, `:295-296`).

### Pillar 2: Visuals (2/4) — WARNING

Genuinely fixed: pill controls everywhere (`.btn` `app.css:357`, inputs/selects `:528`, segmented `:480, 497`, rail links `:1114`, stepper `:867`); radius tiers tokenized (`:107-113`) and applied (panel 20px `:1564`, card 16px `:709`, dialog window 24px `:1914`); queue rows now contain `<span>`s not block `<div>`s inside `<button>` (`dashboard.js:478-493`); `#duplicates-content` no longer reuses `.sos-form` (`dashboard.html:259` → `.dup-groups` `app.css:1585-1589`); one accent selection language on both pages (`app.css:829-844`).

Residuals:

- **Broken CSS shipped in the refactor (WARNING):** an orphaned declaration block with a stray closing brace sits at `app.css:699-704` immediately after `.inset-title > span:last-child` (`:694-698`). The stylesheet's brace balance is −1; browsers drop the orphan block, so the intended `.inset-title` flex space-between layout (`display:flex; justify-content:space-between…`) never applies. Every SOS section title/hint pair is affected. This also undermines the addendum's "no clipped controls" screenshot claim — the layout loss is silent, not clipping.
- **Window tier is nominal:** `--surface-window` aliases `--bg` and `--surface-panel` aliases `--surface` (`app.css:30-35`), so Window→Panel is one tonal step; the 24px window radius is used only by the dialog (`:1914`) — no shell surface carries it (`.detail-pane` `:1409-1414`, `.sos-shell` `:645-652` are radius-less). "Window/Panel/Card tiers (24/20/16)" overstates what is rendered.
- **Inspector focal competition unchanged:** sev tag + status chip + Verified/Unverified chip + Immediate Danger chip at equal weight (`dashboard.js:653-658`), then two header buttons (`:662-669`). The body is still five-plus visually identical `.panel` boxes (`:648, 675, 701, 715, 718` + reasons `:554`) differentiated by headings alone.
- **SOS CTA still not anchored:** the 52px pill sits in normal flow after the full form (`index.html:251-260`); DESIGN.md:73 still claims an "anchored" button and the page comment claims the CTA is in the first viewport (`index.html:13`) — implausible below a three-section form on a phone.
- **Glass remains** on the sticky SOS header (`app.css:628-630`, blur 20px + translucent surface). Premium allows blur only for a floating bar over scrolling content with contrast checked; it is also the heaviest paint on victims' low-end phones. Flagged, lower severity than the orphan block.
- **Icon discipline unchanged:** duplicated inline SVGs, 16/18px only (`.icon`/`.icon-lg` `app.css:243-254`), radio checks at stroke-width 2.5 vs 2 elsewhere (`index.html:96`), lifecycle done marker still a `✓` text entity (`dashboard.js:537`).

### Pillar 3: Color (3/4) — WARNING

Verified improvements: computed/grep audit finds **zero `rgba()` and zero hex literals outside `:root`** in `app.css` (all alpha values tokenized at `:39-44, 55-56, 70, 76, 81, 117-119`); danger selection removed (`:829-844, 943-948`); `.sev-p3` neutral (`:1500-1503`); single blue accent both pages. Token values are unchanged from the pre-refactor audit, so its computed AA pairs still hold (e.g. `--text-secondary` on white ~7.1:1, white on `--accent` ~4.8:1, `--danger-text` on `--danger-soft` ~7.6:1).

Residuals:

- Dialog pairs border **and** shadow (`app.css:1913-1917`) against premium's border-or-shadow rule; panels/toast/segmented-thumb are correctly single-mechanism (border-only `:1563`, shadow-only `:1958`).
- `--warn #d97706` on white is ~3.19:1 and still exposed as `.dot-warn` (`:343`) — passes non-text 3:1 by 0.19, remains a latent trap if reused for text.
- Disabled buttons at `opacity: 0.48` (`:383-386`) drop well below 4.5:1 (WCAG-exempt for disabled controls; noted so nobody "fixes" it by removing the disabled state).
- Brand mark keeps a persistent red square in both page headers (`:264-274`) — DESIGN.md:86 sanctions it, but it means red is present in chrome even with no incident, slightly diluting the P0 signal.
- Neutral ramp is shallow despite many aliases (`:30-38`): bg/window, surface/panel/elevated and secondary/card are duplicate values, so tonal depth is ~3 steps, not a ramp.

### Pillar 4: Typography (2/4) — WARNING

Verified improvements: Inter 400/500/600 bundled locally with system fallback (`app.css:1-23, 86-87`); six token sizes (`:89-94`); zero px font-size literals and zero `font-weight: 700` declarations in the stylesheet (grep); base is now 16px (`:91`) and `.inset-input` inherits it (`:743`), killing the iOS focus-zoom defect; SOS H1 uses the 28px display tier at 600 (`:660-664`); the 11px `.step-meta` literal is now `--text-xs` (`:1696`).

Residuals:

- **12px remains the de-facto informational size against the 14px minimum.** `--text-xs: 0.75rem` (`:89`) is used 23 times in CSS (chips `:304`, segmented `:501`, sev tags `:1476`, table headers `:1811`, timeline times `:1864`) plus 27 class occurrences across HTML/JS (e.g. `dashboard.html:182`, `index.html:54`). The addendum concedes this ("12px remains for timestamps/table headers/meta") — under the stated Horizon minimum that is a pillar-level miss, not a minor residual. This is the main reason the self-assessed 3 is not sustained.
- **Weight hierarchy still flattened:** 600 appears in 29 declarations vs 500 in 9 and one explicit 400 (the `@font-face` block) — semibold/bold-default is applied to chips, tags, labels, table headers and queue locations throughout. The bundled 500 (controls/labels) is a deliberate third weight in DESIGN.md:68, but it is not the Horizon strong/regular pairing the brief cites.
- **Utility axes still coupled:** `.text-xs`/`.text-sm` force muted colors and `.fw-600` forces `--text` (`app.css:1967-1972`) — acknowledged as descoped in the addendum (deviation 5), still a real constraint (a small loud label needs a second override).
- **Documentation drift:** DESIGN.md frontmatter still declares body `0.9375rem` (15px) (`DESIGN.md:24`) against the shipped 1rem (`app.css:91`).

### Pillar 5: Spacing (2/4) — WARNING

Verified improvements: a declared token scale exists (`app.css:97-103`); the headline grouping defect is fixed — inspector gap 24px (`:1547`) vs panel-internal 12px (`:1568`) is now 2×; panel padding is tokenized (`:1565`); SOS section rhythm is tokenized (shell/form gaps `sp-6` `:648-651, 671-675` vs inset-section `sp-2` `:683`); modal padding `sp-6` (`:1926`).

Residuals:

- **Components still bypass the scale with literal px beyond icon/stepper geometry** (contra the addendum's narrower admission): chip `padding: 5px 10px; gap: 6px` (`:298-299`), segmented `gap: 2px` (`:483`), icon offset `left: 10px` (`:580`), rail count `1px 7px` (`:1148`), rail unit `5px 6px` (`:1185`), queue-row `gap: 5px` (`:1441`), table cell `10px 12px` (`:1804`). ~100 literal-px declarations outside `:root` overall (including legitimate icon geometry).
- **Three input heights persist:** `.input` 44px (`:526`), workspace-toolbar override 40px (`:1298`), `.inset-input` 28px (`:740`).
- **Nested-radius rule not applied:** panel 20px radius with 20/24px padding (`:1564-1565`) containing 16px-radius notices (`:593`) — inner radius should approach outer−padding.
- **Magic numbers remain:** `scroll-padding-top`/`scroll-margin-top: 72px` duplicate the sticky header height (`:145, 174`); segmented small-screen radius is a 20px literal matching the panel tier by coincidence (`:489`); `--sp-1` is (ab)used as a radius at `:759, 1893`.
- **DESIGN.md frontmatter spacing omits steps the CSS ships:** frontmatter lists 4/8/16/24 (`DESIGN.md:39-43`) vs CSS 4/8/12/16/20/24/32 (`app.css:97-103`) — the 20px step is adopted in code but undeclared in the doc's scale.

### Pillar 6: Experience Design (2/4) — WARNING, with one specific BLOCKER

Verified improvements (genuine, keep them): inspector poll guard + scroll preservation (`dashboard.js:513-520, 506-511`); queue scroll preservation (`:419-423`); resolve confirmation dialog (`dashboard.html:317-331`, `dashboard.js:885-896, 932-952, 1043-1045`); tablist arrows/roving tabindex (`dashboard.js:324-329, 1072-1086`); assign-disabled reason now shown (`:684`); skeleton pulse animation added (`app.css:1895-1901`); switch and inset-input focus styles are now explicit (`:991-994, 756-760`); `prefers-reduced-motion` block intact (`:1996-2003`); SOS submit disables+relabels and preserves the token (`sos.js:103-111, 324-345`).

Residuals:

- **BLOCKER (keyboard flows) — poll rebuilds still destroy focus outside the inspector.** `renderMasterQueue` replaces `queueList.innerHTML` on every 3s poll (`dashboard.js:419-423` via `setQueueHtml`, called `:496`; poll at `:1134`). Scroll is preserved but a keyboard-focused queue-row `<button>` is destroyed and focus drops to `<body>` every cycle. The same rebuild pattern applies to the dispatches/duplicates/logs tables (`:736, 756, 799, 825`), so a focused incident link in the audit log is likewise wiped mid-task. The inspector guard fixed the named BLOCKER from the original audit for the inspector only; the equivalent defect survives for every other focusable list. Fix: skip table/queue rebuilds while focus is contained (same guard shape as `:519`), or restore focus by `data-select-id`/`data-action`+`data-id` after rebuild.
- **Inspector freeze has a stale-data cost:** while focus is inside or the note is dirty, the inspector never re-renders (`:513-520`) and shows no freshness indicator — a coordinator can act on superseded state (e.g. another coordinator resolving the incident) until blur. A note typed for incident A is also silently lost when switching to incident B (dataset mismatch `:515` forces rebuild). Mitigation is acceptable UX, but the frozen state should be visible ("updates paused while editing").
- **Fine-pointer targets miss the 40px floor** (see verified-claims above): `.seg-btn` 36px (`app.css:494`) is the primary queue filter on laptops, `.btn-link` 28px (`:447`) is used for incident links in tables (`dashboard.js:733, 749, 783, 820`). The coarse-pointer list (`app.css:463-472`) omits `.ios-switch` and `.inset-input` entirely.
- **Error surface unchanged:** `Promise.all` all-or-nothing polling (`dashboard.js:283-288`) still flags the whole workspace on one endpoint failure (`:305-312`), and on cold load stacks the error banner over a false "No SOS incidents recorded" empty state (`:432-439`). Verify/assign/status failures still surface only as a 3-second auto-dismissing toast with no retry (`:129-136, 1014, 1033, 1057`); dashboard actions disable the button but never relabel or set `aria-busy` (`:1004, 1023, 1047`; dialogs `:907, 935`) — the SOS "Sending SOS…" pattern (`sos.js:106`) was not generalized.
- **Loading shape:** the queue skeleton is still three generic bars in a panel (`dashboard.html:186-190`), not shaped like sev-tag/ID/location rows, despite the new pulse.
- **Information still disappears below 1024px:** responder units and node health are `display:none` (`app.css:1159-1171, 1208-1231`) with no relocation on tablet/mobile.

### Where the self-addendum is overstated

1. **Typography 3 → 2:** the addendum's own admission that 12px remains for timestamps/table headers/meta concedes the Horizon 14px minimum; 12px is the single most-used informational size in the product.
2. **Experience Design 3 → 2:** "40px fine / 44px coarse targets" and "exactly 1 primary per inspector state (measured)" are both falsified by enumeration (`.seg-btn` 36px and `.btn-link` 28px on fine pointers, `app.css:494, 447`; zero-primary REVIEWED state, `dashboard.js:570-583, 694`). The poll-guard claim omits queue/table focus destruction.
3. **Visuals 3 → 2:** "Window/Panel/Card tiers (24/20/16)" — the 24px window radius renders only on the dialog (`app.css:1914`) and the surface tokens alias (`:30-35`); the panel stack and 4-chip header are admitted but still scored as minor. The orphan CSS block at `:699-704` is unreported.
4. **Spacing 3 → 2:** "Icon/stepper geometry literals remain" understates literal padding/gap in chips, tables and rail rows (`app.css:298-299, 1148, 1185, 1804`).
5. **Copywriting 3 sustained, wording overstated:** "sentence-case sweep" covers the HTML pages but not JS-rendered kv labels/buttons or the raw-caps audit table (`dashboard.js:704-711, 819`).
6. **Stale addendum lines:** "dark semantic remap added" (addendum Color row), dark-mode screenshots and contrast, and deviations 2/6 (system-stack-as-primary, dark-follows-`prefers-color-scheme`) describe a superseded direction — current code is light-only with bundled Inter (`app.css:1-23, 26, 131-132`; `DESIGN.md:80-81`). The addendum's Playwright/hardware claims were not re-verified in this code-only audit and should not be read as current evidence.

### Prioritized residual gaps (real defects still present)

1. **Poll rebuilds destroy keyboard focus in queue and tables** (`dashboard.js:419-423, 736, 756, 799, 825, 1134`) — extend the inspector guard pattern to contained focus in queue/tables, or restore focus by data attributes after rebuild; show a "updates paused while editing" affordance for the frozen inspector (`:513-520`).
2. **Fine-pointer targets below the product's own 40px floor:** `.seg-btn` 36px (`app.css:494`), `.btn-link` 28px (`:447`), `.ios-switch` 28px tall (`:960-961`), `.inset-input` 28px (`:740`), coarse stepper width 40px (`:872-873`). Raise seg/btn-link to 40px fine; give switch/inset rows 40px+ hit areas.
3. **Invalid CSS orphan block breaks `.inset-title` layout** (`app.css:699-704`, brace balance −1) — merge the flex declarations into the `.inset-title` rule (`:687-692`) and delete the stray block; add a CSS parse check to the verification habit that missed it.
4. **12px `--text-xs` is the de-facto size** (`app.css:89, 304, 501, 1476, 1811`) against the 14px minimum — promote informational text (table headers, chips, meta, timestamps) to `--text-sm` and reserve 12px for nothing, or explicitly re-baseline the minimum in DESIGN.md.
5. **All-or-nothing polling + toast-only action errors** (`dashboard.js:283-288, 129-136, 1014-1057`) — switch to per-endpoint handling, persistent inline errors with retry for verify/assign/status, and `aria-busy`/relabel on in-flight dashboard actions.
6. **Inspector hierarchy:** demote Verified/status chips from the title row to a meta line (`dashboard.js:653-658`) so severity+danger carry the alert weight; give the REVIEWED state a defined primary (Assign is the next action per `:694` but renders secondary, `:682`).
7. **SOS CTA not anchored** (`index.html:251-260` vs `DESIGN.md:73`) — sticky bottom action bar inside the form column with safe-area inset, or correct DESIGN.md if in-flow is deliberate.
8. **Copy sweep completion:** JS kv labels/buttons to sentence case (`dashboard.js:575, 578, 581, 704, 706, 711`), `actionLabel()` in the audit table (`:819`), descriptive labels instead of bare "Open" (`:611, 620`), and fix the `sos.js:341` button-name mismatch.
9. **Token/doc drift:** tokenize chip/table/rail literal padding (`app.css:298-299, 1148, 1185, 1804`), unify the three input heights (`:526, 740, 1298`), and update DESIGN.md frontmatter/body to shipped values (16px base `:24`, spacing scale `:39-43`, blur 20px and button copy `:73`).
10. **Rail content vanishes below 1024px** (`app.css:1159-1171, 1208-1231`) — relocate responder units/node health into the workspace on small screens instead of hiding fleet status from tablet coordinators.

---

## Files Audited (re-audit)

- `data/css/app.css` (2003 lines — Inter `@font-face`, tokens, all components, both pages; includes the orphan block at `:699-704`)
- `data/index.html` (277 lines — SOS portal)
- `data/dashboard.html` (335 lines — coordinator workspace, merge + resolve dialogs)
- `data/js/dashboard.js` (1138 lines — inspector/queue/tables, polling, dialogs, tablist)
- `data/js/sos.js` (350 lines — submit/validation/status)
- `DESIGN.md` (101 lines — intended system; frontmatter drift noted at `:24, 39-43, 73`)
- `data/fonts/` directory listing (inter-400/500/600.woff2 present)
- This review file (pre-refactor section + implementer addendum preserved above)
