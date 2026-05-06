const cameraOnlineEl = document.getElementById("camera-online");
const stationCountEl = document.getElementById("station-count");
const cameraIpEl = document.getElementById("camera-ip");
const lastErrorEl = document.getElementById("last-error");
const statusJsonEl = document.getElementById("status-json");
const captureImageEl = document.getElementById("capture-image");
const captureStatusEl = document.getElementById("capture-status");
const logListEl = document.getElementById("log-list");
const refreshStatusBtn = document.getElementById("refresh-status");
const refreshCaptureBtn = document.getElementById("refresh-capture");
const liveCaptureEnabledEl = document.getElementById("live-capture-enabled");
const liveCaptureIntervalEl = document.getElementById("live-capture-interval");

let captureTimer = null;
let captureInFlight = false;

function formatTime(timestampMs) {
  if (!timestampMs) {
    return "未收到";
  }

  return new Date(timestampMs).toLocaleString();
}

function setOnlineState(online) {
  cameraOnlineEl.textContent = online ? "在线" : "离线";
  cameraOnlineEl.className = online ? "ok" : "warn";
}

function setUiError(message) {
  lastErrorEl.textContent = message || "无";
}

function setCaptureStatus(message) {
  captureStatusEl.textContent = message;
}

function getLiveCaptureIntervalMs() {
  return Number.parseInt(liveCaptureIntervalEl.value, 10) || 2000;
}

async function fetchStatus() {
  try {
    const response = await fetch("/api/camera/status", { cache: "no-store" });
    if (!response.ok) {
      throw new Error("status request failed");
    }

    const data = await response.json();
    setOnlineState(Boolean(data.online));
    stationCountEl.textContent = data.station_count ?? 0;
    cameraIpEl.textContent = data.camera_ip ?? "192.168.4.2";
    setUiError(data.last_error || "无");

    const prettyStatus = {
      online: data.online,
      last_success: formatTime(data.last_success_ms),
      last_status_fetch: formatTime(data.last_status_fetch_ms),
      last_capture_fetch: formatTime(data.last_capture_fetch_ms),
      last_log: formatTime(data.last_log_ms),
      status_http_code: data.last_status_http_code,
      capture_http_code: data.last_capture_http_code,
      camera_status: data.camera_status ?? data.camera_status_raw ?? null
    };
    statusJsonEl.textContent = JSON.stringify(prettyStatus, null, 2);
  } catch (error) {
    setOnlineState(false);
    statusJsonEl.textContent = "状态接口访问失败";
    setUiError("状态刷新失败");
  }
}

async function fetchLogs() {
  try {
    const response = await fetch("/api/logs", { cache: "no-store" });
    if (!response.ok) {
      throw new Error("logs request failed");
    }

    const data = await response.json();
    if (!Array.isArray(data.logs) || data.logs.length === 0) {
      logListEl.textContent = "暂未收到日志";
      return;
    }

    logListEl.textContent = data.logs
      .map((entry) => `[${formatTime(entry.timestamp_ms)}] ${entry.message}`)
      .join("\n");
    logListEl.scrollTop = logListEl.scrollHeight;
  } catch (error) {
    logListEl.textContent = "日志接口访问失败";
  }
}

function refreshCapture() {
  if (captureInFlight) {
    return;
  }

  captureInFlight = true;
  setCaptureStatus(`图像刷新中... (${getLiveCaptureIntervalMs()}ms)`);
  captureImageEl.src = `/api/camera/capture?t=${Date.now()}`;
}

function refreshAll() {
  fetchStatus();
  fetchLogs();
}

function updateLiveCaptureTimer() {
  if (captureTimer !== null) {
    clearInterval(captureTimer);
    captureTimer = null;
  }

  if (!liveCaptureEnabledEl.checked) {
    setCaptureStatus("实时图像已暂停");
    return;
  }

  const intervalMs = getLiveCaptureIntervalMs();
  setCaptureStatus(`实时图像已开启，间隔 ${intervalMs}ms`);
  captureTimer = setInterval(() => {
    refreshCapture();
  }, intervalMs);
}

refreshStatusBtn.addEventListener("click", refreshAll);
refreshCaptureBtn.addEventListener("click", refreshCapture);
liveCaptureEnabledEl.addEventListener("change", updateLiveCaptureTimer);
liveCaptureIntervalEl.addEventListener("change", updateLiveCaptureTimer);
captureImageEl.addEventListener("error", () => {
  captureInFlight = false;
  setCaptureStatus("图像刷新失败");
  setUiError("图像获取失败");
});
captureImageEl.addEventListener("load", () => {
  captureInFlight = false;
  setCaptureStatus(`最近更新 ${new Date().toLocaleTimeString()}`);
  if (lastErrorEl.textContent === "图像获取失败") {
    setUiError("无");
  }
});

refreshAll();
refreshCapture();
updateLiveCaptureTimer();
setInterval(refreshAll, 4000);
