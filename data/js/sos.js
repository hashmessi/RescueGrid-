(function () {
  "use strict";

  var TOKEN_KEY = "rescuegrid_draft_token";

  var form = document.getElementById("sos-form");
  var formCard = document.getElementById("form-card");
  var submitBtn = document.getElementById("submit-btn");
  var submitBtnLabel = document.getElementById("submit-btn-label");
  var errorBanner = document.getElementById("error-banner");
  var errorTitle = document.getElementById("error-title");
  var errorMsg = document.getElementById("error-message");
  var dismissErrorBtn = document.getElementById("dismiss-error-btn");

  var successPanel = document.getElementById("success-panel");
  var ticketIdEl = document.getElementById("ticket-id");
  var successSeverity = document.getElementById("success-severity");
  var successMeta = document.getElementById("success-meta");
  var successSummary = document.getElementById("success-summary");
  var newSosBtn = document.getElementById("new-sos-btn");

  var areaInput = document.getElementById("area");
  var areaError = document.getElementById("area-error");
  var landmarkInput = document.getElementById("landmark");
  var reporterInput = document.getElementById("reporter_name");
  var descInput = document.getElementById("description");
  var peopleInput = document.getElementById("people_affected");
  var decBtn = document.getElementById("people-dec");
  var incBtn = document.getElementById("people-inc");
  var dangerCheckbox = document.getElementById("immediate_danger");
  var dangerStateLabel = document.getElementById("danger-state-label");
  var vulnNone = document.getElementById("vuln-none");
  var vulnCheckboxes = form.querySelectorAll('input[name="vulnerability"]');

    var nodeStatusPill = document.getElementById("node-status");
  var nodeDot = document.getElementById("node-dot");
  var nodeStatusText = document.getElementById("node-status-text");
  var recentState = document.getElementById("recent-state");
  var refreshBtn = document.getElementById("refresh-btn");

  function createClientToken() {
    if (window.crypto && typeof window.crypto.randomUUID === "function") {
      return window.crypto.randomUUID();
    }
    var rand = Math.floor(Math.random() * 0xffffffff).toString(16).padStart(8, "0");
    return "rg-" + Date.now().toString(16) + "-" + rand;
  }

  function getOrCreateToken() {
    var token = "";
    try {
      token = window.sessionStorage.getItem(TOKEN_KEY) || "";
    } catch (_) {
      token = "";
    }
    if (!token) {
      token = createClientToken();
      try {
        window.sessionStorage.setItem(TOKEN_KEY, token);
      } catch (_) {}
    }
    return token;
  }

  function resetToken() {
    var next = createClientToken();
    try {
      window.sessionStorage.setItem(TOKEN_KEY, next);
    } catch (_) {}
    return next;
  }

  var activeToken = getOrCreateToken();
  var isSubmitting = false;
  var hasUnsavedInput = false;

  function showError(title, message) {
    errorTitle.textContent = title;
    errorMsg.textContent = message;
    errorBanner.classList.remove("hidden");
  }

  function hideError() {
    errorBanner.classList.add("hidden");
  }

  function validateArea(showMsg) {
    var val = (areaInput.value || "").trim();
    if (!val) {
      if (showMsg) {
        areaInput.classList.add("input-error");
        areaError.textContent = "Enter your building, street, or block so responders can locate you.";
        areaError.classList.remove("hidden");
      }
      return false;
    }
    areaInput.classList.remove("input-error");
    areaError.textContent = "";
    areaError.classList.add("hidden");
    return true;
  }

  function setSubmitting(busy) {
    isSubmitting = busy;
    submitBtn.disabled = busy;
    submitBtnLabel.textContent = busy ? "Sending SOS…" : "Send SOS request";
    var controls = form.querySelectorAll("input, textarea, button");
    for (var i = 0; i < controls.length; i++) {
      controls[i].disabled = busy;
    }
  }

  function syncDangerLabel() {
    var on = dangerCheckbox.checked;
    dangerStateLabel.textContent = on ? "On" : "Off";
    dangerStateLabel.classList.toggle("text-danger", on);
  }

  function syncVulnCheckboxes(source) {
    if (source === vulnNone && vulnNone.checked) {
      for (var i = 0; i < vulnCheckboxes.length; i++) {
        vulnCheckboxes[i].checked = false;
      }
      return;
    }
    var anyChecked = false;
    for (var j = 0; j < vulnCheckboxes.length; j++) {
      if (vulnCheckboxes[j].checked) {
        anyChecked = true;
        break;
      }
    }
    vulnNone.checked = !anyChecked;
  }

  function prettyEnum(value) {
    var labels = {
      TRAPPED: "Trapped or evacuation needed",
      MEDICAL: "Medical emergency",
      FLOODED: "Flooded or water inundation",
      SUPPLIES: "Supplies",
      OTHER: "Other",
      RECEIVED: "Received",
      REVIEWED: "Reviewed",
      ASSIGNED: "Assigned",
      IN_PROGRESS: "In progress",
      RESOLVED: "Resolved"
    };
    return labels[value] || value || "-";
  }

  function severityClass(sev) {
    if (sev === "P0") return "sev-tag sev-p0";
    if (sev === "P1") return "sev-tag sev-p1";
    if (sev === "P3") return "sev-tag sev-p3";
    return "sev-tag sev-p2";
  }

  function renderSuccess(payload) {
    var inc = payload.incident;
    ticketIdEl.textContent = inc.id || "INC-0000";
    successSeverity.textContent = inc.severity || "P2";
    successSeverity.className = severityClass(inc.severity);
    successMeta.textContent = payload.duplicate_token
      ? "This matched a report already saved on the local node. No duplicate was created."
      : "Saved on the local rescue node. Keep your ticket number for the coordinators.";

    var locText = (inc.location && inc.location.area ? inc.location.area : "-") +
      (inc.location && inc.location.landmark ? ", " + inc.location.landmark : "");
    var rows = [
      ["Location", locText],
      ["Category", prettyEnum(inc.category)],
      ["People", String(inc.people_affected || 1)],
      ["Priority", inc.severity || "P2"],
      ["Status", prettyEnum(inc.status || "RECEIVED")]
    ];

    if (inc.possible_duplicate_of) {
      rows.push(["Duplicate Flag", "Possible match to " + inc.possible_duplicate_of]);
    }

    successSummary.innerHTML = "";
    for (var i = 0; i < rows.length; i++) {
      var wrap = document.createElement("div");
      wrap.className = "kv-grid-row";
      var dt = document.createElement("dt");
      dt.textContent = rows[i][0];
      var dd = document.createElement("dd");
      dd.textContent = rows[i][1];
      wrap.appendChild(dt);
      wrap.appendChild(dd);
      successSummary.appendChild(wrap);
    }

    formCard.classList.add("hidden");
    successPanel.classList.remove("hidden");
    hasUnsavedInput = false;
    hideError();
  }

  async function refreshNodeStatus() {
    nodeDot.className = "dot dot-warn";
    nodeStatusPill.className = "status-chip";
    nodeStatusText.textContent = "Checking node…";
    try {
      var res = await fetch("/api/system", { cache: "no-store" });
      if (!res.ok) {
        throw new Error("HTTP " + res.status);
      }
      var sys = await res.json();
      nodeDot.className = "dot dot-ok";
      nodeStatusPill.className = "status-chip status-chip-ok";
      nodeStatusText.textContent = "Node ready";

      recentState.textContent =
        "Local node connected (" + (sys.ssid || "RESCUEGRID-SOS") + "). " +
        (sys.incident_count || 0) + " of " + (sys.max_incidents || 60) + " record slots in use.";
    } catch (_) {
      nodeDot.className = "dot dot-danger";
      nodeStatusPill.className = "status-chip status-chip-danger";
      nodeStatusText.textContent = "Node unreachable";
      recentState.textContent = "Cannot reach the local node at 192.168.4.1. Stay connected to RESCUEGRID-SOS Wi-Fi, then press Refresh status.";
    }
  }

  decBtn.addEventListener("click", function () {
    var val = parseInt(peopleInput.value, 10) || 1;
    peopleInput.value = String(Math.max(1, val - 1));
  });

  incBtn.addEventListener("click", function () {
    var val = parseInt(peopleInput.value, 10) || 1;
    peopleInput.value = String(Math.min(999, val + 1));
  });

  areaInput.addEventListener("blur", function () {
    validateArea(true);
  });

  areaInput.addEventListener("input", function () {
    hasUnsavedInput = Boolean((areaInput.value || "").trim() || (descInput.value || "").trim());
    if ((areaInput.value || "").trim()) {
      validateArea(false);
    }
  });

  descInput.addEventListener("input", function () {
    hasUnsavedInput = Boolean((areaInput.value || "").trim() || (descInput.value || "").trim());
  });

  dangerCheckbox.addEventListener("change", syncDangerLabel);

  vulnNone.addEventListener("change", function () {
    syncVulnCheckboxes(vulnNone);
  });

  for (var v = 0; v < vulnCheckboxes.length; v++) {
    vulnCheckboxes[v].addEventListener("change", function (ev) {
      syncVulnCheckboxes(ev.target);
    });
  }

  dismissErrorBtn.addEventListener("click", hideError);
  refreshBtn.addEventListener("click", refreshNodeStatus);

  newSosBtn.addEventListener("click", function () {
    form.reset();
    peopleInput.value = "1";
    vulnNone.checked = true;
    syncDangerLabel();
    validateArea(false);
    activeToken = resetToken();
    hasUnsavedInput = false;
    successPanel.classList.add("hidden");
    formCard.classList.remove("hidden");
    hideError();
    areaInput.focus();
  });

  window.addEventListener("beforeunload", function (event) {
    if (hasUnsavedInput && !formCard.classList.contains("hidden")) {
      event.preventDefault();
      event.returnValue = "";
    }
  });

  form.addEventListener("submit", async function (event) {
    event.preventDefault();
    if (isSubmitting) {
      return;
    }

    if (!validateArea(true)) {
      showError("Location required", "Enter your building, street, or block so responders can locate you.");
      areaInput.focus();
      return;
    }

    var categoryEl = form.querySelector('input[name="category"]:checked');
    var vulnerability = [];
    for (var i = 0; i < vulnCheckboxes.length; i++) {
      if (vulnCheckboxes[i].checked) {
        vulnerability.push(vulnCheckboxes[i].value);
      }
    }

    var payload = {
      client_token: activeToken,
      reporter_name: (reporterInput.value || "").trim(),
      location: {
        area: (areaInput.value || "").trim(),
        landmark: (landmarkInput.value || "").trim()
      },
      category: categoryEl ? categoryEl.value : "OTHER",
      people_affected: Math.max(1, Math.min(999, parseInt(peopleInput.value, 10) || 1)),
      vulnerability: vulnerability,
      immediate_danger: dangerCheckbox.checked,
      description: (descInput.value || "").trim()
    };

    hideError();
    setSubmitting(true);

    try {
      var response = await fetch("/api/incidents", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload)
      });
      var data = await response.json().catch(function () { return {}; });
      if (!response.ok || !data.incident) {
        throw new Error(data.error || ("Server error HTTP " + response.status));
      }
      renderSuccess(data);
      activeToken = resetToken();
      refreshNodeStatus();
    } catch (err) {
      showError(
        "SOS not confirmed",
        (err && err.message ? err.message + ". " : "") +
        "Your retry token is preserved. Tap Send SOS Request again without creating duplicates."
      );
    } finally {
      setSubmitting(false);
    }
  });

  syncDangerLabel();
  refreshNodeStatus();
})();
