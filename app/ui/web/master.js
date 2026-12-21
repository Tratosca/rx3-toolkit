// SPDX-License-Identifier: MPL-2.0
// The receiver belongs to the desktop process. Visiting another tab stops
// status polling only, so the operator can keep working while audio flows.
(function () {
  var screen = document.getElementById("master");
  var device = document.getElementById("master-device");
  var button = document.getElementById("master-action");
  var refresh = document.getElementById("master-refresh");
  var status = {state: "idle"};
  var available = false, busy = false, timer = null, version = 0;

  function running() {
    return status.state === "waiting" || status.state === "streaming";
  }

  function render() {
    var t = window.i18n.t;
    var state = status.state;
    var locked = running() || state === "external";
    var title = document.getElementById("master-state");
    title.dataset.state = state;
    title.textContent = t("master." + state);
    var detail = status.message || t("master." + state + "Hint");
    if (state === "idle" && !available) detail = t("master.unavailable");
    else if (state === "idle" && !device.value) detail = t("master.noOutput");
    document.getElementById("master-detail").textContent = detail;
    button.textContent = t(running() ? "master.stop" : "master.start");
    button.disabled = busy || (!running() && (!available || !device.value || locked));
    refresh.disabled = busy || running();
    device.disabled = busy || locked || !available;
    document.getElementById("master-stats").hidden = state !== "streaming";
    if (state === "streaming") {
      document.getElementById("master-peer").textContent = status.peer;
      document.getElementById("master-rate").textContent = window.i18n.number(status.rate) + " Hz";
      document.getElementById("master-queue").textContent = window.i18n.number(status.queueMs) + " ms";
      document.getElementById("master-drops").textContent = status.gaps + " / " + status.resets;
    }
  }

  function populate(info) {
    available = Boolean(info && info.available);
    var devices = info ? info.devices : [];
    var wanted = running() && status.device ? status.device : device.value || (info && info.selected);
    device.replaceChildren(new Option(window.i18n.t("master.choose"), ""));
    devices.forEach(function (name) { device.add(new Option(name, name)); });
    if (running() && wanted && !devices.includes(wanted)) device.add(new Option(wanted, wanted));
    device.value = wanted || "";
    if (device.selectedIndex < 0) device.selectedIndex = 0;
  }

  // A slow poll started before Stop must never repaint the old state.
  async function update(operation, scan) {
    clearTimeout(timer);
    var current = ++version;
    busy = scan || operation !== "audio_status";
    if (busy) render();
    var value = operation === "audio_start"
      ? await window.rx3.ask(operation, device.value)
      : await window.rx3.ask(operation);
    if (version !== current) return;
    status = value || {state:"error"};
    if (scan) {
      var info = await window.rx3.ask("audio_devices");
      if (version !== current) return;
      populate(info);
    }
    busy = false;
    render();
    if (!screen.hidden && (running() || status.state === "external")) {
      timer = setTimeout(function () { update("audio_status", false); }, 1000);
    }
  }

  device.addEventListener("change", render);
  button.addEventListener("click", function () {
    update(running() ? "audio_stop" : "audio_start", false);
  });
  refresh.addEventListener("click", function () { update("audio_status", true); });
  window.addEventListener("rx3screen", function (event) {
    clearTimeout(timer);
    if (event.detail.name === "master" && !busy) update("audio_status", true);
  });
  window.addEventListener("rx3language", function () {
    if (device.options.length) device.options[0].text = window.i18n.t("master.choose");
    render();
  });
})();
