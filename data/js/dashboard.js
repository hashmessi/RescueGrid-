(function () {
  "use strict";

  var POLL_MS = 3000;
  var CATEGORY_LABELS = {
    TRAPPED: "Trapped or evacuation needed",
    MEDICAL: "Medical emergency",
    FLOODED: "Flooded or water inundation",
    SUPPLIES: "Supplies",
    OTHER: "Other"
  };

  var VULNERABILITY_LABELS = {
    ELDERLY: "Elderly",
    CHILD: "Child",
    INFANT: "Infant",
    DISABLED: "Disabled",
    PREGNANT: "Pregnant"
  };

  function vulnerabilitySummary(list) {
    if (!list || !list.length) return "None flagged";
    return list.map(function (v) { return VULNERABILITY_LABELS[v] || v; }).join(", ");
  }

  var SEVERITY_RANK = { P0: 0, P1: 1, P2: 2, P3: 3 };
  var LIFECYCLE_ORDER = ["RECEIVED", "REVIEWED", "ASSIGNED", "IN_PROGRESS", "RESOLVED"];

  var state = {
    tab: "queue",
    selectedId: null,
    mobileInspectorOpen: false,
    search: "",
    sort: "priority",
    filter: "active",
    auditFilter: "ALL",
    incidents: [],
    responders: [],
    system: null,
    audit: [],
    detailData: null,
    loading: true,
    pollError: ""
  };

  var pollTimer = null;
  var toastTimer = null;
  var lastTriggerEl = null;

  var mainTabs = document.getElementById("main-tabs");
  var workspaceTitle = document.getElementById("workspace-title");
  var queueFilterSeg = document.getElementById("queue-filter-seg");
  var auditFilterSeg = document.getElementById("audit-filter-seg");
  var searchWrap = document.getElementById("search-wrap");
  var searchInput = document.getElementById("search-input");
  var sortSelect = document.getElementById("sort-select");
  var summaryStrip = document.getElementById("summary-strip");

  var dashError = document.getElementById("dash-error");
  var dashErrorTitle = document.getElementById("dash-error-title");
  var dashErrorMsg = document.getElementById("dash-error-msg");
  var dashRetryBtn = document.getElementById("dash-retry-btn");

  var pillOffline = document.getElementById("pill-offline");
  var pillOfflineDot = document.getElementById("pill-offline-dot");
  var pillOfflineText = document.getElementById("pill-offline-text");
  var pillClients = document.getElementById("pill-clients");

  var viewQueue = document.getElementById("view-queue");
  var viewDispatches = document.getElementById("view-dispatches");
  var viewDuplicates = document.getElementById("view-duplicates");
  var viewLogs = document.getElementById("view-logs");

  var queueCount = document.getElementById("queue-count");
  var queueList = document.getElementById("queue-list");
  var inspectorContent = document.getElementById("inspector-content");
  var inspectorBackBtn = document.getElementById("inspector-back-btn");

  var railUnits = document.getElementById("rail-units");
  var unitsTableBody = document.getElementById("units-table-body");
  var dispatchesTableBody = document.getElementById("dispatches-table-body");
  var duplicatesContent = document.getElementById("duplicates-content");
  var auditTableBody = document.getElementById("audit-table-body");

  var mergeModal = document.getElementById("merge-modal");
  var mergeForm = document.getElementById("merge-form");
  var mergeSelect = document.getElementById("merge-parent-select");
  var mergeErr = document.getElementById("merge-modal-err");
  var mergeSubmit = document.getElementById("merge-submit-btn");
  var mergeTargetId = "";
  var resolveModal = document.getElementById("resolve-modal");
  var resolveForm = document.getElementById("resolve-form");
  var resolveErr = document.getElementById("resolve-modal-err");
  var resolveSubmit = document.getElementById("resolve-submit-btn");
  var resolveTargetId = "";
  var resolveNotes = "";

  var toastEl = document.getElementById("toast");

  function esc(str) {
    return String(str == null ? "" : str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function formatDuration(ms) {
    var totalSec = Math.max(0, Math.floor((ms || 0) / 1000));
    var hrs = Math.floor(totalSec / 3600);
    var mins = Math.floor((totalSec % 3600) / 60);
    var secs = totalSec % 60;
    if (hrs > 0) {
      return String(hrs).padStart(2, "0") + "h " + String(mins).padStart(2, "0") + "m";
    }
    return String(mins).padStart(2, "0") + "m " + String(secs).padStart(2, "0") + "s";
  }

  function formatRelativeAge(inc) {
    if (!state.system) return "Boot #" + (inc.boot_epoch || 1);
    if (inc.boot_epoch && state.system.boot_count && inc.boot_epoch < state.system.boot_count) {
      return "Boot #" + inc.boot_epoch;
    }
    var diff = Math.max(0, (state.system.uptime_ms || 0) - (inc.created_at_ms || 0));
    return "+" + formatDuration(diff);
  }

  function showToast(msg) {
    toastEl.textContent = msg;
    toastEl.classList.remove("hidden");
    if (toastTimer) clearTimeout(toastTimer);
    toastTimer = setTimeout(function () {
      toastEl.classList.add("hidden");
    }, 3000);
  }

  function sevClass(sev) {
    if (sev === "P0") return "sev-p0";
    if (sev === "P1") return "sev-p1";
    if (sev === "P3") return "sev-p3";
    return "sev-p2";
  }

  function statusLabel(status) {
    var labels = {
      RECEIVED: "Received",
      REVIEWED: "Reviewed",
      ASSIGNED: "Assigned",
      IN_PROGRESS: "In progress",
      RESOLVED: "Resolved"
    };
    return labels[status] || String(status || "").replace(/_/g, " ");
  }

  function actionLabel(action) {
    var text = String(action || "").replace(/_/g, " ").toLowerCase();
    return text.charAt(0).toUpperCase() + text.slice(1);
  }

  function statusChip(status) {
    var label = statusLabel(status || "RECEIVED");
    if (status === "RESOLVED") return '<span class="status-chip status-chip-ok">' + esc(label) + "</span>";
    if (status === "ASSIGNED" || status === "IN_PROGRESS") return '<span class="status-chip status-chip-accent">' + esc(label) + "</span>";
    return '<span class="status-chip">' + esc(label) + "</span>";
  }

  function formatLocation(inc) {
    var area = inc.location && inc.location.area ? inc.location.area : "Unspecified location";
    var landmark = inc.location && inc.location.landmark ? inc.location.landmark : "";
    return landmark ? area + ", " + landmark : area;
  }

  function findIncident(id) {
    for (var i = 0; i < state.incidents.length; i++) {
      if (state.incidents[i].id === id) return state.incidents[i];
    }
    return null;
  }

  function syncUrl() {
    var params = new URLSearchParams();
    if (state.tab !== "queue") params.set("tab", state.tab);
    if (state.selectedId && (state.mobileInspectorOpen || state.tab === "queue")) {
      params.set("incident", state.selectedId);
    }
    if (state.search) params.set("q", state.search);
    if (state.sort !== "priority") params.set("sort", state.sort);
    if (state.filter !== "active") params.set("filter", state.filter);
    var qs = params.toString();
    window.history.replaceState(null, "", window.location.pathname + (qs ? "?" + qs : ""));
  }

  function readUrlState() {
    var params = new URLSearchParams(window.location.search);
    var incId = params.get("incident");
    var tab = params.get("tab") || "queue";
    if (["queue", "dispatches", "duplicates", "logs"].indexOf(tab) === -1) {
      tab = "queue";
    }
    state.tab = tab;
    state.selectedId = incId ? incId.trim() : null;
    state.mobileInspectorOpen = Boolean(incId);
    state.search = params.get("q") || "";
    state.sort = params.get("sort") || "priority";
    state.filter = params.get("filter") || "active";

    searchInput.value = state.search;
    sortSelect.value = state.sort;
  }

  function getFilteredSortedIncidents() {
    var q = state.search.trim().toLowerCase();
    var list = state.incidents.filter(function (inc) {
      if (state.filter === "active") {
        if (inc.status === "RESOLVED" || inc.parent_id) return false;
      } else if (state.filter === "p0") {
        if (inc.severity !== "P0" || inc.status === "RESOLVED") return false;
      } else if (state.filter === "unverified") {
        if (inc.confidence === "VERIFIED" || inc.status === "RESOLVED") return false;
      } else if (state.filter === "duplicates") {
        if (!inc.possible_duplicate_of && !inc.parent_id) return false;
      } else if (state.filter === "resolved") {
        if (inc.status !== "RESOLVED") return false;
      }

      if (!q) return true;
      var hay = [
        inc.id,
        inc.location && inc.location.area,
        inc.location && inc.location.landmark,
        inc.category,
        inc.description,
        inc.assigned_team,
        inc.reporter_name
      ].join(" ").toLowerCase();
      return hay.indexOf(q) !== -1;
    });

    list.sort(function (a, b) {
      if (state.sort === "newest") {
        if ((b.boot_epoch || 0) !== (a.boot_epoch || 0)) return (b.boot_epoch || 0) - (a.boot_epoch || 0);
        return (b.created_at_ms || 0) - (a.created_at_ms || 0);
      }
      if (state.sort === "people") {
        if ((b.people_affected || 1) !== (a.people_affected || 1)) return (b.people_affected || 1) - (a.people_affected || 1);
      }
      var ra = SEVERITY_RANK[a.severity] != null ? SEVERITY_RANK[a.severity] : 9;
      var rb = SEVERITY_RANK[b.severity] != null ? SEVERITY_RANK[b.severity] : 9;
      if (ra !== rb) return ra - rb;
      if ((a.boot_epoch || 0) !== (b.boot_epoch || 0)) return (a.boot_epoch || 0) - (b.boot_epoch || 0);
      return (a.created_at_ms || 0) - (b.created_at_ms || 0);
    });

    return list;
  }

  async function apiRequest(url, options) {
    var opts = options || {};
    opts.cache = "no-store";
    var res = await fetch(url, opts);
    var data = await res.json().catch(function () { return {}; });
    if (!res.ok) {
      throw new Error(data.error || ("Request failed (HTTP " + res.status + ")"));
    }
    return data;
  }

  async function fetchDetailIfNeeded() {
    if (!state.selectedId) {
      state.detailData = null;
      return;
    }
    try {
      state.detailData = await apiRequest("/api/incidents/" + encodeURIComponent(state.selectedId));
    } catch (_) {
      state.detailData = null;
    }
  }

  async function fetchAllData() {
    try {
      var results = await Promise.allSettled([
        apiRequest("/api/system"),
        apiRequest("/api/incidents"),
        apiRequest("/api/responders"),
        apiRequest("/api/audit?limit=100")
      ]);
      if (results[0].status === "fulfilled") state.system = results[0].value;
      if (results[1].status === "fulfilled" && Array.isArray(results[1].value.incidents)) {
        state.incidents = results[1].value.incidents;
      }
      if (results[2].status === "fulfilled" && Array.isArray(results[2].value.responders)) {
        state.responders = results[2].value.responders;
      }
      if (results[3].status === "fulfilled" && Array.isArray(results[3].value.entries)) {
        state.audit = results[3].value.entries;
      }
      var criticalDown = results[0].status !== "fulfilled" && results[1].status !== "fulfilled";

      var visible = getFilteredSortedIncidents();
      if (!state.selectedId && visible.length) {
        state.selectedId = visible[0].id;
      } else if (state.selectedId && !findIncident(state.selectedId)) {
        state.selectedId = visible.length ? visible[0].id : null;
      }

      await fetchDetailIfNeeded();
      state.loading = false;
      if (criticalDown) {
        var reason = (results[0].reason || results[1].reason || {});
        state.pollError = reason.message || "ESP32 node unreachable";
        dashErrorTitle.textContent = "Local node unreachable";
        dashErrorMsg.textContent = state.pollError + ". Verify Wi-Fi connection to RESCUEGRID-SOS.";
        dashError.classList.remove("hidden");
      } else {
        state.pollError = "";
        dashError.classList.add("hidden");
      }
    } catch (err) {
      state.loading = false;
      state.pollError = err && err.message ? err.message : "ESP32 node unreachable";
      dashErrorTitle.textContent = "Local node unreachable";
      dashErrorMsg.textContent = state.pollError + ". Verify Wi-Fi connection to RESCUEGRID-SOS.";
      dashError.classList.remove("hidden");
    }
    render();
  }

  function renderChrome() {
    var titles = {
      queue: "Rescue queue",
      dispatches: "Responder dispatches",
      duplicates: "Duplicate analyzer",
      logs: "Audit log"
    };
    workspaceTitle.textContent = titles[state.tab] || "Rescue queue";

    var tabBtns = mainTabs.querySelectorAll("[data-tab]");
    for (var i = 0; i < tabBtns.length; i++) {
      var btn = tabBtns[i];
      btn.setAttribute("aria-selected", btn.getAttribute("data-tab") === state.tab ? "true" : "false");
      btn.tabIndex = btn.getAttribute("data-tab") === state.tab ? 0 : -1;
    }

    var isQueue = state.tab === "queue";
    var isLogs = state.tab === "logs";
    queueFilterSeg.classList.toggle("hidden", !isQueue);
    auditFilterSeg.classList.toggle("hidden", !isLogs);
    searchWrap.classList.toggle("hidden", !isQueue);
    sortSelect.classList.toggle("hidden", !isQueue);
    summaryStrip.classList.toggle("hidden", !isQueue);

    var qSegBtns = queueFilterSeg.querySelectorAll("[data-filter]");
    for (var f = 0; f < qSegBtns.length; f++) {
      qSegBtns[f].setAttribute("aria-pressed", qSegBtns[f].getAttribute("data-filter") === state.filter ? "true" : "false");
    }

    var aSegBtns = auditFilterSeg.querySelectorAll("[data-audit]");
    for (var a = 0; a < aSegBtns.length; a++) {
      aSegBtns[a].setAttribute("aria-pressed", aSegBtns[a].getAttribute("data-audit") === state.auditFilter ? "true" : "false");
    }

    if (state.system && !state.pollError) {
      pillOffline.className = "status-chip status-chip-ok";
      pillOfflineDot.className = "dot dot-ok";
      pillOfflineText.textContent = "Offline Ready";
      pillClients.textContent = String(state.system.connected_clients || 0) + " clients";

      var used = state.system.littlefs_used || 0;
      var total = Math.max(1, state.system.littlefs_total || 1);
      var pct = Math.min(100, Math.round((used / total) * 100));
      document.getElementById("health-fs-text").textContent = Math.round(used / 1024) + " KB / " + Math.round(total / 1024) + " KB";
      document.getElementById("health-fs-bar").setAttribute("aria-valuenow", String(pct));
      document.getElementById("health-fs-fill").style.transform = "scaleX(" + (pct / 100).toFixed(3) + ")";
      document.getElementById("health-boot").textContent = "Boot #" + (state.system.boot_count || 1);
      document.getElementById("health-heap").textContent = Math.round((state.system.free_heap || 0) / 1024) + " KB heap";
      document.getElementById("health-records").textContent = (state.system.incident_count || 0) + " / " + (state.system.max_incidents || 60) + " records";
      document.getElementById("health-uptime").textContent = formatDuration(state.system.uptime_ms);
    } else if (state.pollError) {
      pillOffline.className = "status-chip status-chip-danger";
      pillOfflineDot.className = "dot dot-danger";
      pillOfflineText.textContent = "Node Offline";
    }

    var activeCount = 0;
    var p0Count = 0;
    var resolvedCount = 0;
    var dupCount = 0;
    for (var k = 0; k < state.incidents.length; k++) {
      var inc = state.incidents[k];
      if (inc.possible_duplicate_of || inc.parent_id || (inc.related_ids && inc.related_ids.length)) {
        dupCount++;
      }
      if (inc.parent_id) continue;
      if (inc.status === "RESOLVED") {
        resolvedCount++;
      } else {
        activeCount++;
        if (inc.severity === "P0") p0Count++;
      }
    }

    var deployedTeams = 0;
    for (var r = 0; r < state.responders.length; r++) {
      if (!state.responders[r].available) deployedTeams++;
    }

    document.getElementById("nav-count-queue").textContent = String(activeCount);
    document.getElementById("nav-count-dispatches").textContent = String(deployedTeams);
    document.getElementById("nav-count-duplicates").textContent = String(dupCount);
    document.getElementById("nav-count-logs").textContent = String(state.audit.length);

    document.getElementById("sum-active").textContent = String(activeCount);
    document.getElementById("sum-p0").textContent = String(p0Count);
    document.getElementById("sum-teams").textContent = deployedTeams + "/" + state.responders.length;
    document.getElementById("sum-resolved").textContent = String(resolvedCount);

    var unitsHtml = "";
    for (var u = 0; u < state.responders.length; u++) {
      var unit = state.responders[u];
      unitsHtml +=
        '<div class="rail-unit">' +
          '<span class="rail-unit-left">' +
            '<span class="dot ' + (unit.available ? "dot-ok" : "dot-accent") + '" aria-hidden="true"></span>' +
            '<span class="rail-unit-name">' + esc(unit.name) + "</span>" +
          "</span>" +
          '<span class="rail-unit-meta">' + (unit.available ? "Free" : esc(unit.assigned_incident_id || "Busy")) + "</span>" +
        "</div>";
    }
    railUnits.innerHTML = unitsHtml;
  }

  function captureFocus(container) {
    var ae = document.activeElement;
    if (!ae || !container.contains(ae)) return null;
    return {
      id: ae.id || "",
      action: ae.getAttribute("data-action") || "",
      did: ae.getAttribute("data-id") || "",
      sel: ae.getAttribute("data-select-id") || ""
    };
  }

  function restoreFocus(container, key) {
    if (!key) return;
    var target = null;
    if (key.sel) target = container.querySelector('[data-select-id="' + key.sel + '"]');
    else if (key.action) target = container.querySelector('[data-action="' + key.action + '"][data-id="' + key.did + '"]');
    else if (key.id) target = container.querySelector("#" + key.id);
    if (target && typeof target.focus === "function") target.focus();
  }

  function setQueueHtml(html) {
    var scrollTop = queueList.scrollTop;
    var focusKey = captureFocus(queueList);
    queueList.innerHTML = html;
    queueList.scrollTop = scrollTop;
    restoreFocus(queueList, focusKey);
  }

  function renderMasterQueue() {
    if (state.loading) return;

    var list = getFilteredSortedIncidents();
    queueCount.textContent = String(list.length);
    viewQueue.classList.toggle("has-selection", Boolean(state.mobileInspectorOpen && state.selectedId));

    if (state.incidents.length === 0) {
      setQueueHtml(
        '<div class="empty-box">' +
          "<h3>" + (state.pollError ? "Local node unreachable" : "No SOS incidents recorded") + "</h3>" +
          "<p>" + (state.pollError
            ? "Reports could not be loaded from the ESP32 node. Check the Wi-Fi connection, then press Try again above."
            : "Devices connected to RESCUEGRID-SOS Wi-Fi can submit emergency reports from the victim SOS portal.") + "</p>" +
          (state.pollError ? "" : '<a href="/" class="btn btn-primary">Open SOS portal</a>') +
        "</div>");
      return;
    }

    if (list.length === 0) {
      setQueueHtml(
        '<div class="empty-box">' +
          "<h3>No matching incidents</h3>" +
          "<p>Adjust your search query or filter tab to inspect other records.</p>" +
          '<button type="button" class="btn" id="reset-filters-btn">Show active queue</button>' +
        "</div>");
      return;
    }

    var html = "";
    for (var i = 0; i < list.length; i++) {
      var inc = list[i];
      var selected = inc.id === state.selectedId;
      var vuln = (inc.vulnerability && inc.vulnerability.length) ? ", " + vulnerabilitySummary(inc.vulnerability) : "";
      var peopleLabel = String(inc.people_affected || 1) + (inc.people_affected === 1 ? " person" : " people") + vuln;

      var flags = [];
      if (inc.immediate_danger) {
        flags.push('<span class="fw-600 text-danger">Immediate danger</span>');
      }
      if (inc.confidence === "UNVERIFIED") {
        flags.push('<span class="text-warn">Unverified</span>');
      } else {
        flags.push('<span class="text-accent">Verified</span>');
      }
      if (inc.assigned_team) {
        flags.push('<span class="fw-600">' + esc(inc.assigned_team) + "</span>");
      }
      if (inc.possible_duplicate_of && !inc.parent_id) {
        flags.push('<span class="text-warn">Possible duplicate of ' + esc(inc.possible_duplicate_of) + "</span>");
      } else if (inc.parent_id) {
        flags.push('<span>Linked to ' + esc(inc.parent_id) + "</span>");
      }

      html +=
        '<button type="button" class="queue-row" data-select-id="' + esc(inc.id) + '" aria-current="' + (selected ? "true" : "false") + '">' +
          '<span class="queue-row-top">' +
            '<span class="queue-row-id">' +
              '<span class="sev-tag ' + sevClass(inc.severity) + '" translate="no">' + esc(inc.severity) + "</span>" +
              '<span class="mono fw-600" translate="no">' + esc(inc.id) + "</span>" +
            "</span>" +
            '<span class="text-xs tabular">' + esc(formatRelativeAge(inc)) + "</span>" +
          "</span>" +
          '<span class="queue-row-loc">' + esc(formatLocation(inc)) + "</span>" +
          '<span class="queue-row-meta">' +
            "<span>" + esc(CATEGORY_LABELS[inc.category] || inc.category) + ", " + esc(peopleLabel) + "</span>" +
            "<span>" + esc(statusLabel(inc.status)) + "</span>" +
          "</span>" +
          (inc.description ? '<span class="queue-row-desc">' + esc(inc.description) + "</span>" : "") +
          '<span class="queue-row-flags">' + flags.join("") + "</span>" +
        "</button>";
    }

    setQueueHtml(html);
  }

  function renderInspector() {
    var detail = state.detailData;
    var inc = detail && detail.incident && detail.incident.id === state.selectedId
      ? detail.incident
      : (state.selectedId ? findIncident(state.selectedId) : null);

    var inspectorPane = inspectorContent.parentElement;
    function setInspectorHtml(html) {
      var paneScroll = inspectorPane ? inspectorPane.scrollTop : 0;
      inspectorContent.innerHTML = html;
      inspectorContent.dataset.incId = inc ? inc.id : "";
      if (inspectorPane) inspectorPane.scrollTop = paneScroll;
    }

    // Poll safety: never rebuild the inspector under the coordinator. A rebuild
    // would wipe focus and any unsaved operational note typed since the last render.
    if (inc && inspectorContent.dataset.incId === inc.id) {
      var activeEl = document.activeElement;
      var liveNote = inspectorContent.querySelector("#inline-notes-input");
      var noteDirty = liveNote && liveNote.value !== (inc.resolution_notes || "");
      if ((activeEl && inspectorContent.contains(activeEl)) || noteDirty) return;
    }

    if (!inc) {
      setInspectorHtml(
        '<div class="panel empty-box">' +
          "<h3>Select an incident to inspect</h3>" +
          "<p>Choose any SOS report from the rescue queue to verify priority, assign responders, or link duplicates.</p>" +
        "</div>");
      return;
    }

    var currentIdx = LIFECYCLE_ORDER.indexOf(inc.status);
    if (currentIdx < 0) currentIdx = 0;
    var stepNames = ["Received", "Reviewed", "Assigned", "In Progress", "Resolved"];
    var stepsHtml = "";
    for (var s = 0; s < LIFECYCLE_ORDER.length; s++) {
      var cls = s < currentIdx ? "is-done" : (s === currentIdx ? "is-active" : "");
      var symbol = s < currentIdx ? "&#10003;" : String(s + 1);
      var meta = s < currentIdx ? "Done" : (s === currentIdx ? "+" + formatDuration(inc.updated_at_ms) : "Pending");
      stepsHtml +=
        '<li class="lifecycle-step ' + cls + '">' +
          '<span class="step-dot">' + symbol + "</span>" +
          '<span class="step-name">' + esc(stepNames[s]) + "</span>" +
          '<span class="step-meta tabular">' + esc(meta) + "</span>" +
        "</li>";
    }

    var reasonsHtml = "";
    if (inc.priority_reasons && inc.priority_reasons.length) {
      var items = "";
      for (var r = 0; r < inc.priority_reasons.length; r++) {
        items += "<li>" + esc(inc.priority_reasons[r]) + "</li>";
      }
      reasonsHtml =
        '<div class="panel">' +
          '<h3>Why this priority</h3>' +
          '<ul class="reason-list">' + items + "</ul>" +
        "</div>";
    }

    var teamOptions = "";
    var usableCount = 0;
    for (var t = 0; t < state.responders.length; t++) {
      var unit = state.responders[t];
      var usable = unit.available || unit.assigned_incident_id === inc.id;
      if (usable) usableCount++;
      var label = unit.name + " (" + (usable ? "Available" : "On " + unit.assigned_incident_id) + ")";
      teamOptions += '<option value="' + esc(unit.name) + '"' + (usable ? "" : " disabled") + (inc.assigned_team === unit.name ? " selected" : "") + ">" + esc(label) + "</option>";
    }

    var nextTransition = "";
    var nextLabel = "";
    if (!inc.parent_id && inc.status !== "RESOLVED") {
      if (inc.status === "RECEIVED") {
        nextTransition = "REVIEWED";
        nextLabel = "Mark reviewed";
      } else if (inc.status === "ASSIGNED") {
        nextTransition = "IN_PROGRESS";
        nextLabel = "Start response";
      } else if (inc.status === "IN_PROGRESS") {
        nextTransition = "RESOLVED";
        nextLabel = "Mark resolved";
      }
    }
    // Exactly one primary per inspector state: the lifecycle advance, or Assign
    // when REVIEWED has no lifecycle button of its own.
    var assignClass = nextTransition ? "btn" : "btn btn-primary";

    var linkedReports = (detail && detail.linked_reports) ? detail.linked_reports : [];
    var relatedReports = (detail && detail.related_reports) ? detail.related_reports : [];
    var dupRows = "";

    if (inc.parent_id) {
      dupRows +=
        '<div class="notice notice-warn">' +
          '<span>Linked non-destructively under parent <strong class="mono" translate="no">' + esc(inc.parent_id) + "</strong></span>" +
          '<button type="button" class="btn btn-sm" data-action="inspect" data-id="' + esc(inc.parent_id) + '">Open parent</button>' +
        "</div>";
    } else if (inc.possible_duplicate_of) {
      dupRows +=
        '<div class="notice notice-warn">' +
          '<span>Possible duplicate of <strong class="mono" translate="no">' + esc(inc.possible_duplicate_of) + "</strong></span>" +
          '<div class="flex-row">' +
            '<button type="button" class="btn btn-sm" data-action="inspect" data-id="' + esc(inc.possible_duplicate_of) + '">View original</button>' +
            
          "</div>" +
        "</div>";
    }

    for (var l = 0; l < linkedReports.length; l++) {
      var lr = linkedReports[l];
      dupRows +=
        '<div class="flex-between">' +
          '<span><strong class="mono" translate="no">' + esc(lr.id) + "</strong> (" + esc(formatLocation(lr)) + ")</span>" +
          '<button type="button" class="btn btn-sm" data-action="inspect" data-id="' + esc(lr.id) + '">Inspect</button>' +
        "</div>";
    }

    for (var rr = 0; rr < relatedReports.length; rr++) {
      var rel = relatedReports[rr];
      dupRows +=
        '<div class="flex-between">' +
          '<span><strong class="mono" translate="no">' + esc(rel.id) + "</strong> Spatial match (" + esc(rel.category) + ")</span>" +
          '<button type="button" class="btn btn-sm" data-action="inspect" data-id="' + esc(rel.id) + '">Inspect</button>' +
        "</div>";
    }

    var incAudit = state.audit.filter(function (e) { return e.incident_id === inc.id; });
    var timelineHtml = "";
    if (!incAudit.length) {
      timelineHtml = '<li class="text-xs">No audit events recorded yet.</li>';
    } else {
      for (var a = 0; a < incAudit.length; a++) {
        var ev = incAudit[a];
        timelineHtml +=
          '<li class="timeline-item ' + (a === incAudit.length - 1 ? "is-latest" : "") + '">' +
            '<span class="timeline-dot" aria-hidden="true"></span>' +
            "<div>" +
              '<div class="timeline-head">' +
                '<span class="timeline-title">' + esc(actionLabel(ev.action)) + "</span>" +
                '<span class="timeline-time mono">Boot #' + esc(ev.boot_epoch) + " +" + esc(formatDuration(ev.ts_ms)) + "</span>" +
              "</div>" +
              '<div class="timeline-desc">' + esc(ev.details) + " (" + esc(ev.actor) + ")</div>" +
            "</div>" +
          "</li>";
      }
    }

    var vulnSummary = vulnerabilitySummary(inc.vulnerability);

    setInspectorHtml(
      '<section class="panel">' +
        '<div class="inspector-head">' +
          '<div class="inspector-title-group">' +
            '<div class="inspector-title-row">' +
              '<h2 class="mono" translate="no">' + esc(inc.id) + "</h2>" +
              '<span class="sev-tag ' + sevClass(inc.severity) + '">' + esc(inc.severity) + "</span>" +
              statusChip(inc.status) +
              (inc.immediate_danger ? '<span class="status-chip status-chip-danger">Immediate danger</span>' : "") +
            "</div>" +
            '<p class="inspector-sub">' + esc(formatLocation(inc)) + " (" + esc(CATEGORY_LABELS[inc.category] || inc.category) + ")</p>" +
          "</div>" +
          '<div class="flex-row">' +
            (inc.confidence !== "VERIFIED" && !inc.parent_id
              ? '<button type="button" class="btn btn-sm" data-action="verify" data-id="' + esc(inc.id) + '">Verify report</button>'
              : "") +
            (!inc.parent_id && inc.status !== "RESOLVED"
              ? '<button type="button" class="btn btn-sm" data-action="open-merge" data-id="' + esc(inc.id) + '">Link duplicate</button>'
              : "") +
          "</div>" +
        "</div>" +
        '<ol class="lifecycle-steps" aria-label="Lifecycle progress">' + stepsHtml + "</ol>" +
      "</section>" +

      (!inc.parent_id && inc.status !== "RESOLVED"
        ? '<section class="panel">' +
            '<h3>Dispatch and triage actions</h3>' +
            '<div class="triage-grid">' +
              '<div>' +
                '<label class="text-xs fw-600" for="inline-assign-select">Responder Unit</label>' +
                '<div class="inline-form-row mt-1">' +
                  '<select id="inline-assign-select" name="assigned_team" class="select">' + teamOptions + "</select>" +
                  '<button type="button" class="' + assignClass + '" data-action="inline-assign" data-id="' + esc(inc.id) + '"' + (usableCount === 0 ? " disabled" : "") + ">" + (inc.assigned_team ? "Reassign" : "Assign") + "</button>" +
                "</div>" +
                (usableCount === 0 ? '<p class="text-xs mt-1">No responder unit is available right now. A unit frees up when its active incident is resolved.</p>' : "") +
              "</div>" +
              (nextTransition
                ? '<div>' +
                    '<label class="text-xs fw-600" for="inline-notes-input">Operational note (optional)</label>' +
                    '<div class="inline-form-row mt-1">' +
                      '<input id="inline-notes-input" name="resolution_notes" type="text" class="input" maxlength="300" autocomplete="off" value="' + esc(inc.resolution_notes || "") + '" placeholder="Field update or resolution note…">' +
                      '<button type="button" class="btn btn-primary" data-action="inline-status" data-next="' + esc(nextTransition) + '" data-id="' + esc(inc.id) + '">' + esc(nextLabel) + "</button>" +
                    "</div>" +
                  "</div>"
                : '<div class="text-xs">Assign a responder unit to move this incident to active response.</div>') +
            "</div>" +
          "</section>"
        : "") +

      reasonsHtml +

      '<section class="panel">' +
        '<h3>Report details</h3>' +
        '<dl class="kv-grid">' +
          '<div class="kv-grid-row"><dt>People affected</dt><dd>' + esc(inc.people_affected) + "</dd></div>" +
          '<div class="kv-grid-row"><dt>Vulnerability</dt><dd>' + esc(vulnSummary) + "</dd></div>" +
          '<div class="kv-grid-row"><dt>Assigned unit</dt><dd>' + esc(inc.assigned_team || "Unassigned") + "</dd></div>" +
          '<div class="kv-grid-row"><dt>Reporter</dt><dd>' + esc(inc.reporter_name || "Anonymous") + "</dd></div>" +
          '<div class="kv-grid-row"><dt>Recorded</dt><dd class="mono">Boot #' + esc(inc.boot_epoch) + " (+" + esc(formatDuration(inc.created_at_ms)) + ")</dd></div>" +
        "</dl>" +
        '<div><div class="text-xs fw-600">Description</div><p class="text-sm mt-1">' + esc(inc.description || "No additional description provided.") + "</p></div>" +
        (inc.resolution_notes ? '<div><div class="text-xs fw-600">Operational Notes</div><p class="text-sm mt-1">' + esc(inc.resolution_notes) + "</p></div>" : "") +
      "</section>" +

      (dupRows
        ? '<section class="panel"><h3>Duplicate and spatial links</h3>' + dupRows + '<p class="text-xs">Duplicate Engine preserves every SOS submission non-destructively in LittleFS.</p></section>'
        : "") +

      '<section class="panel">' +
        '<h3>Recovery and audit timeline</h3>' +
        '<ol class="timeline">' + timelineHtml + "</ol>" +
      "</section>");
  }

  function renderDispatches() {
    var unitsHtml = "";
    for (var i = 0; i < state.responders.length; i++) {
      var r = state.responders[i];
      unitsHtml +=
        "<tr>" +
          '<td class="fw-600">' + esc(r.name) + "</td>" +
          "<td>" + esc(r.role) + "</td>" +
          "<td>" + (r.available ? '<span class="status-chip status-chip-ok">Available</span>' : '<span class="status-chip status-chip-accent">Deployed</span>') + "</td>" +
          "<td>" + (r.assigned_incident_id ? '<button type="button" class="btn-link mono" data-action="inspect" data-id="' + esc(r.assigned_incident_id) + '">' + esc(r.assigned_incident_id) + "</button>" : '<span class="text-xs">Basecamp</span>') + "</td>" +
        "</tr>";
    }
    var unitsFocus = captureFocus(unitsTableBody);
    unitsTableBody.innerHTML = unitsHtml;
    restoreFocus(unitsTableBody, unitsFocus);

    var active = state.incidents.filter(function (inc) { return !inc.parent_id && inc.status !== "RESOLVED"; });
    if (!active.length) {
      var emptyFocus = captureFocus(dispatchesTableBody);
      dispatchesTableBody.innerHTML = '<tr><td colspan="5" class="text-xs">No active incidents awaiting dispatch.</td></tr>';
      restoreFocus(dispatchesTableBody, emptyFocus);
      return;
    }

    var rowsHtml = "";
    for (var j = 0; j < active.length; j++) {
      var item = active[j];
      rowsHtml +=
        "<tr>" +
          '<td><button type="button" class="btn-link mono" data-action="inspect" data-id="' + esc(item.id) + '">' + esc(item.id) + "</button></td>" +
          '<td><span class="sev-tag ' + sevClass(item.severity) + '">' + esc(item.severity) + "</span></td>" +
          "<td>" + esc(formatLocation(item)) + "</td>" +
          "<td>" + statusChip(item.status) + "</td>" +
          "<td>" + (item.assigned_team ? esc(item.assigned_team) : '<span class="text-xs">Unassigned</span>') + "</td>" +
        "</tr>";
    }
    var rowsFocus = captureFocus(dispatchesTableBody);
    dispatchesTableBody.innerHTML = rowsHtml;
    restoreFocus(dispatchesTableBody, rowsFocus);
  }

  function renderDuplicates() {
    var flagged = state.incidents.filter(function (inc) {
      return inc.possible_duplicate_of || inc.parent_id || (inc.related_ids && inc.related_ids.length);
    });

    if (!flagged.length) {
      var dupEmptyFocus = captureFocus(duplicatesContent);
      duplicatesContent.innerHTML =
        '<div class="empty-box">' +
          "<h3>No duplicate or spatial matches detected</h3>" +
          "<p>When multiple reports share a normalized location, they appear here for non-destructive linking.</p>" +
        "</div>";
      restoreFocus(duplicatesContent, dupEmptyFocus);
      return;
    }

    var html = "";
    for (var i = 0; i < flagged.length; i++) {
      var inc = flagged[i];
      var parentId = inc.parent_id || inc.possible_duplicate_of;
      var parent = parentId ? findIncident(parentId) : null;

      html +=
        '<div class="notice">' +
          "<div>" +
            '<div class="flex-row">' +
              '<button type="button" class="btn-link mono" data-action="inspect" data-id="' + esc(inc.id) + '">' + esc(inc.id) + "</button>" +
              '<span class="sev-tag ' + sevClass(inc.severity) + '">' + esc(inc.severity) + "</span>" +
              "<strong>" + esc(formatLocation(inc)) + "</strong>" +
            "</div>" +
            '<p class="text-xs mt-1">' +
              (inc.parent_id ? "Linked child under " + esc(inc.parent_id) : (parent ? "Possible duplicate of " + esc(parent.id) + " (" + esc(statusLabel(parent.status)) + ")" : "Spatial match: " + esc((inc.related_ids || []).join(", ")))) +
            "</p>" +
          "</div>" +
          '<div class="flex-row">' +
            (!inc.parent_id && inc.status !== "RESOLVED"
              ? '<button type="button" class="btn btn-sm" data-action="open-merge" data-id="' + esc(inc.id) + '">Link to parent</button>'
              : "") +
            '<button type="button" class="btn btn-sm" data-action="inspect" data-id="' + esc(inc.id) + '">Inspect</button>' +
          "</div>" +
        "</div>";
    }
    var dupFocus = captureFocus(duplicatesContent);
    duplicatesContent.innerHTML = html;
    restoreFocus(duplicatesContent, dupFocus);
  }

  function renderLogs() {
    var entries = state.audit.filter(function (e) {
      return state.auditFilter === "ALL" || e.action === state.auditFilter;
    });

    if (!entries.length) {
      var auditEmptyFocus = captureFocus(auditTableBody);
      auditTableBody.innerHTML = '<tr><td colspan="6" class="text-xs">No audit events match this filter.</td></tr>';
      restoreFocus(auditTableBody, auditEmptyFocus);
      return;
    }

    var html = "";
    for (var i = entries.length - 1; i >= 0; i--) {
      var e = entries[i];
      html +=
        "<tr>" +
          '<td class="mono">#' + esc(e.boot_epoch) + "</td>" +
          '<td class="mono">+' + esc(formatDuration(e.ts_ms)) + "</td>" +
          '<td><span class="status-chip">' + esc(actionLabel(e.action)) + "</span></td>" +
          '<td><button type="button" class="btn-link mono" data-action="inspect" data-id="' + esc(e.incident_id) + '">' + esc(e.incident_id) + "</button></td>" +
          "<td>" + esc(e.actor) + "</td>" +
          "<td>" + esc(e.details) + "</td>" +
        "</tr>";
    }
    var auditFocus = captureFocus(auditTableBody);
    auditTableBody.innerHTML = html;
    restoreFocus(auditTableBody, auditFocus);
  }

  function render() {
    renderChrome();

    viewQueue.classList.toggle("hidden", state.tab !== "queue");
    viewDispatches.classList.toggle("hidden", state.tab !== "dispatches");
    viewDuplicates.classList.toggle("hidden", state.tab !== "duplicates");
    viewLogs.classList.toggle("hidden", state.tab !== "logs");

    if (state.tab === "queue") {
      renderMasterQueue();
      renderInspector();
    } else if (state.tab === "dispatches") {
      renderDispatches();
    } else if (state.tab === "duplicates") {
      renderDuplicates();
    } else if (state.tab === "logs") {
      renderLogs();
    }
  }

  function openMergeModal(id, triggerEl) {
    var inc = findIncident(id);
    if (!inc) return;
    lastTriggerEl = triggerEl || document.activeElement;
    mergeTargetId = id;
    mergeErr.classList.add("hidden");
    document.getElementById("merge-modal-sub").textContent =
      "Link " + id + " (" + formatLocation(inc) + ") under its primary parent incident:";

    var candidates = state.incidents.filter(function (c) {
      return c.id !== id && !c.parent_id && c.status !== "RESOLVED";
    });

    if (!candidates.length) {
      mergeSelect.innerHTML = '<option value="">No eligible parent incidents available</option>';
      mergeSubmit.disabled = true;
    } else {
      var opts = "";
      for (var i = 0; i < candidates.length; i++) {
        var c = candidates[i];
        opts += '<option value="' + esc(c.id) + '"' + (inc.possible_duplicate_of === c.id ? " selected" : "") + ">" +
          esc(c.id + " (" + formatLocation(c) + ", " + c.severity + ")") + "</option>";
      }
      mergeSelect.innerHTML = opts;
      mergeSubmit.disabled = false;
    }

    if (typeof mergeModal.showModal === "function") mergeModal.showModal();
    else mergeModal.setAttribute("open", "");
  }

  function closeMergeModal() {
    if (typeof mergeModal.close === "function" && mergeModal.open) mergeModal.close();
    else mergeModal.removeAttribute("open");
    if (lastTriggerEl && typeof lastTriggerEl.focus === "function") lastTriggerEl.focus();
  }

  function openResolveModal(id, notes, triggerEl) {
    var inc = findIncident(id);
    if (!inc) return;
    lastTriggerEl = triggerEl || document.activeElement;
    resolveTargetId = id;
    resolveNotes = notes || "";
    resolveErr.classList.add("hidden");
    document.getElementById("resolve-modal-sub").textContent =
      "Mark " + id + " (" + formatLocation(inc) + ") as resolved?";
    if (typeof resolveModal.showModal === "function") resolveModal.showModal();
    else resolveModal.setAttribute("open", "");
  }

  function closeResolveModal() {
    if (typeof resolveModal.close === "function" && resolveModal.open) resolveModal.close();
    else resolveModal.removeAttribute("open");
    if (lastTriggerEl && typeof lastTriggerEl.focus === "function") lastTriggerEl.focus();
  }

  mergeForm.addEventListener("submit", async function (event) {
    event.preventDefault();
    if (!mergeSelect.value) return;
    mergeSubmit.disabled = true;
    mergeErr.classList.add("hidden");
    try {
      await apiRequest("/api/incidents/" + encodeURIComponent(mergeTargetId) + "/merge", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ parent_id: mergeSelect.value })
      });
      closeMergeModal();
      showToast("Linked " + mergeTargetId + " under " + mergeSelect.value);
      if (inspectorContent.contains(document.activeElement)) document.activeElement.blur();
      await fetchAllData();
    } catch (err) {
      mergeErr.textContent = err.message;
      mergeErr.classList.remove("hidden");
    } finally {
      mergeSubmit.disabled = false;
    }
  });

  [mergeModal, resolveModal].forEach(function (modalEl) {
    modalEl.addEventListener("close", function () {
      if (lastTriggerEl && typeof lastTriggerEl.focus === "function") lastTriggerEl.focus();
    });
  });

  resolveForm.addEventListener("submit", async function (event) {
    event.preventDefault();
    if (!resolveTargetId) return;
    resolveSubmit.disabled = true;
    resolveErr.classList.add("hidden");
    try {
      await apiRequest("/api/incidents/" + encodeURIComponent(resolveTargetId) + "/status", {
        method: "PATCH",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ status: "RESOLVED", resolution_notes: resolveNotes })
      });
      closeResolveModal();
      showToast(resolveTargetId + " resolved");
      if (inspectorContent.contains(document.activeElement)) document.activeElement.blur();
      await fetchAllData();
    } catch (err) {
      resolveErr.textContent = err.message;
      resolveErr.classList.remove("hidden");
    } finally {
      resolveSubmit.disabled = false;
    }
  });

  document.addEventListener("click", async function (event) {
    var closeBtn = event.target.closest("[data-close-modal]");
    if (closeBtn) {
      if (closeBtn.getAttribute("data-close-modal") === "resolve-modal") closeResolveModal();
      else closeMergeModal();
      return;
    }

    if (event.target && event.target.id === "reset-filters-btn") {
      state.search = "";
      state.filter = "active";
      searchInput.value = "";
      syncUrl();
      render();
      return;
    }

    var rowBtn = event.target.closest("[data-select-id]");
    if (rowBtn) {
      state.selectedId = rowBtn.getAttribute("data-select-id");
      state.mobileInspectorOpen = true;
      syncUrl();
      await fetchDetailIfNeeded();
      render();
      return;
    }

    var actionEl = event.target.closest("[data-action]");
    if (!actionEl) return;

    var action = actionEl.getAttribute("data-action");
    var id = actionEl.getAttribute("data-id");
    if (!id) return;

    if (action === "inspect") {
      state.tab = "queue";
      state.selectedId = id;
      state.mobileInspectorOpen = true;
      syncUrl();
      await fetchDetailIfNeeded();
      render();
      return;
    }

    if (action === "open-merge") {
      openMergeModal(id, actionEl);
      return;
    }

    if (action === "verify") {
      actionEl.disabled = true;
      actionEl.setAttribute("aria-busy", "true");
      try {
        await apiRequest("/api/incidents/" + encodeURIComponent(id) + "/verify", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: "{}"
        });
        showToast(id + " verified");
        if (inspectorContent.contains(document.activeElement)) document.activeElement.blur();
        await fetchAllData();
      } catch (err) {
        showToast("Verify failed: " + err.message);
        actionEl.removeAttribute("aria-busy");
        actionEl.disabled = false;
      }
      return;
    }

    if (action === "inline-assign") {
      var selectEl = document.getElementById("inline-assign-select");
      if (!selectEl || !selectEl.value) return;
      actionEl.disabled = true;
      actionEl.setAttribute("aria-busy", "true");
      try {
        await apiRequest("/api/incidents/" + encodeURIComponent(id) + "/assign", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ assigned_team: selectEl.value })
        });
        showToast("Assigned " + selectEl.value + " to " + id);
        if (inspectorContent.contains(document.activeElement)) document.activeElement.blur();
        await fetchAllData();
      } catch (err) {
        showToast("Assign failed: " + err.message);
        actionEl.removeAttribute("aria-busy");
        actionEl.disabled = false;
      }
      return;
    }

    if (action === "inline-status") {
      var nextStatus = actionEl.getAttribute("data-next");
      var notesEl = document.getElementById("inline-notes-input");
      var notes = notesEl ? (notesEl.value || "").trim() : "";
      if (nextStatus === "RESOLVED") {
        openResolveModal(id, notes, actionEl);
        return;
      }
      actionEl.disabled = true;
      actionEl.setAttribute("aria-busy", "true");
      try {
        await apiRequest("/api/incidents/" + encodeURIComponent(id) + "/status", {
          method: "PATCH",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ status: nextStatus, resolution_notes: notes })
        });
        showToast(id + " moved to " + statusLabel(nextStatus).toLowerCase());
        if (inspectorContent.contains(document.activeElement)) document.activeElement.blur();
        await fetchAllData();
      } catch (err) {
        showToast("Update failed: " + err.message);
        actionEl.removeAttribute("aria-busy");
        actionEl.disabled = false;
      }
    }
  });

  mainTabs.addEventListener("click", function (event) {
    var tabBtn = event.target.closest("[data-tab]");
    if (!tabBtn) return;
    state.tab = tabBtn.getAttribute("data-tab");
    state.mobileInspectorOpen = false;
    syncUrl();
    render();
  });

  mainTabs.addEventListener("keydown", function (event) {
    var keys = ["ArrowRight", "ArrowDown", "ArrowLeft", "ArrowUp", "Home", "End"];
    if (keys.indexOf(event.key) === -1) return;
    var tabBtns = Array.prototype.slice.call(mainTabs.querySelectorAll("[data-tab]"));
    var current = tabBtns.indexOf(document.activeElement);
    if (current === -1) return;
    event.preventDefault();
    var next = current;
    if (event.key === "ArrowRight" || event.key === "ArrowDown") next = (current + 1) % tabBtns.length;
    else if (event.key === "ArrowLeft" || event.key === "ArrowUp") next = (current - 1 + tabBtns.length) % tabBtns.length;
    else if (event.key === "Home") next = 0;
    else if (event.key === "End") next = tabBtns.length - 1;
    tabBtns[next].click();
    tabBtns[next].focus();
  });

  queueFilterSeg.addEventListener("click", function (event) {
    var seg = event.target.closest("[data-filter]");
    if (!seg) return;
    state.filter = seg.getAttribute("data-filter");
    syncUrl();
    renderMasterQueue();
    renderChrome();
  });

  auditFilterSeg.addEventListener("click", function (event) {
    var seg = event.target.closest("[data-audit]");
    if (!seg) return;
    state.auditFilter = seg.getAttribute("data-audit");
    renderChrome();
    renderLogs();
  });

  inspectorBackBtn.addEventListener("click", function () {
    state.mobileInspectorOpen = false;
    syncUrl();
    renderMasterQueue();
  });

  searchInput.addEventListener("input", function () {
    state.search = searchInput.value;
    syncUrl();
    renderMasterQueue();
  });

  sortSelect.addEventListener("change", function () {
    state.sort = sortSelect.value;
    syncUrl();
    renderMasterQueue();
  });

  document.getElementById("refresh-dispatches-btn").addEventListener("click", fetchAllData);
  document.getElementById("refresh-audit-btn").addEventListener("click", fetchAllData);
  dashRetryBtn.addEventListener("click", fetchAllData);

  window.addEventListener("popstate", function () {
    readUrlState();
    fetchAllData();
  });

  readUrlState();
  fetchAllData();
  pollTimer = setInterval(fetchAllData, POLL_MS);
  window.addEventListener("beforeunload", function () {
    if (pollTimer) clearInterval(pollTimer);
  });
})();
