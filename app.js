
import {
    initializeApp
  } from "https://www.gstatic.com/firebasejs/12.7.0/firebase-app.js";
  
  import {
    getDatabase,
    ref,
    onValue,
    set
  } from "https://www.gstatic.com/firebasejs/12.7.0/firebase-database.js";
  
  import {
    getAuth,
    signInAnonymously
  } from "https://www.gstatic.com/firebasejs/12.7.0/firebase-auth.js";
  
  // =====================================================
  // LEA - ACTIVITY 7
  // DHT11 + PIR + TWO INDEPENDENT LED CONTROLS
  // =====================================================
  
  const firebaseConfig = {
    apiKey: "AIzaSyDwL0Xf3YArAz_bW1ntZV7xWzgsxxyO82g",
    authDomain: "leaa-16562.firebaseapp.com",
    databaseURL: "https://leaa-16562-default-rtdb.europe-west1.firebasedatabase.app",
    projectId: "leaa-16562",
    storageBucket: "lleaa-16562.firebasestorage.app",
    messagingSenderId: "364951684145",
    appId: "1:364951684145:web:d050f211166c5db9c00110",
    measurementId: "G-6BDDQNN76X"
  };
  
  const firebaseApp = initializeApp(firebaseConfig);
  const database = getDatabase(firebaseApp);
  const auth = getAuth(firebaseApp);
  
  const dataRef = ref(database, "ESP32_Data");
  const led1ControlRef = ref(database, "LED_Control/LED1");
  const led2ControlRef = ref(database, "LED_Control/LED2");
  const led1StatusRef = ref(database, "LED_Status/LED1");
  const led2StatusRef = ref(database, "LED_Status/LED2");
  const motionRef = ref(database, "Motion_Status/detected");
  
  // =====================================================
  // VARIABLES
  // =====================================================
  
  let allSensorData = {};
  let selectedDate = "";
  let sensorChart = null;
  
  let manualLedStates = {
    1: false,
    2: false
  };
  
  let actualLedStates = {
    1: false,
    2: false
  };
  
  let motionDetected = false;
  let authReady = false;
  let listenersStarted = false;
  
  // =====================================================
  // DOM ELEMENTS
  // =====================================================
  
  const statusElement =
    document.getElementById("connectionStatus");
  
  const connectionDot =
    document.getElementById("connectionDot");
  
  const currentTemperature =
    document.getElementById("currentTemperature");
  
  const currentHumidity =
    document.getElementById("currentHumidity");
  
  const graphDate =
    document.getElementById("graphDate");
  
  const historyDate =
    document.getElementById("historyDate");
  
  const historyBody =
    document.getElementById("historyTable");
  
  const recordCount =
    document.getElementById("recordCount");
  
  const toggleHistory =
    document.getElementById("toggleHistory");
  
  const historyContent =
    document.getElementById("historyContent");
  
  // =====================================================
  // STATUS DISPLAY
  // =====================================================
  
  function setStatus(message, connected) {
    if (statusElement) {
      statusElement.textContent = message;
    }
  
    if (connectionDot) {
      connectionDot.style.background =
        connected ? "#22c55e" : "#f59e0b";
    }
  }
  
  // =====================================================
  // AUTHENTICATION
  // =====================================================
  
  signInAnonymously(auth)
    .then(() => {
      authReady = true;
  
      console.log("[FIREBASE] Anonymous authentication successful.");
  
      setStatus("Connected to Firebase", true);
  
      initializeFirebaseListeners();
    })
    .catch(error => {
      console.error("[FIREBASE AUTH ERROR]", error);
  
      setStatus("Firebase authentication failed", false);
    });
  
  // =====================================================
  // FIREBASE LISTENERS
  // =====================================================
  
  function initializeFirebaseListeners() {
    if (listenersStarted) return;
  
    listenersStarted = true;
  
    // SENSOR DATA
    onValue(dataRef, snapshot => {
      allSensorData = snapshot.val() || {};
  
      updateDashboard();
  
      setStatus("Connected to Firebase", true);
    }, error => {
      console.error("[SENSOR DATA ERROR]", error);
      setStatus("Firebase connection error", false);
    });
  
    // MANUAL LED 1 COMMAND
    onValue(led1ControlRef, snapshot => {
      manualLedStates[1] = snapshot.val() === true;
      updateLedDisplay(1);
    }, error => {
      console.error("[LED1 CONTROL ERROR]", error);
    });
  
    // MANUAL LED 2 COMMAND
    onValue(led2ControlRef, snapshot => {
      manualLedStates[2] = snapshot.val() === true;
      updateLedDisplay(2);
    }, error => {
      console.error("[LED2 CONTROL ERROR]", error);
    });
  
    // ACTUAL LED 1 STATUS
    onValue(led1StatusRef, snapshot => {
      actualLedStates[1] = snapshot.val() === true;
      updateLedDisplay(1);
    }, error => {
      console.error("[LED1 STATUS ERROR]", error);
    });
  
    // ACTUAL LED 2 STATUS
    onValue(led2StatusRef, snapshot => {
      actualLedStates[2] = snapshot.val() === true;
      updateLedDisplay(2);
    }, error => {
      console.error("[LED2 STATUS ERROR]", error);
    });
  
    // PIR MOTION STATUS
    onValue(motionRef, snapshot => {
      motionDetected = snapshot.val() === true;
      updateMotionDisplay();
    }, error => {
      console.error("[MOTION STATUS ERROR]", error);
    });
  }
  
  // =====================================================
  // PIR MOTION DISPLAY
  // =====================================================
  
  function updateMotionDisplay() {
    const motionElement =
      document.getElementById("motionStatus");
  
    if (!motionElement) return;
  
    motionElement.textContent =
      motionDetected ? "MOTION DETECTED" : "NO MOTION";
  
    motionElement.className =
      "motion-status " +
      (motionDetected ? "motion-active" : "motion-inactive");
  }
  
  // =====================================================
  // SENSOR DATA HELPERS
  // =====================================================
  
  function toNumber(value) {
    const number = Number(value);
    return Number.isFinite(number) ? number : null;
  }
  
  function formatNumber(value) {
    if (value === null || value === undefined) return "--";
    return Number(value).toFixed(1);
  }
  
  function getDateList(data) {
    return Object.keys(data || {})
      .filter(date =>
        data[date] &&
        typeof data[date] === "object"
      )
      .sort()
      .reverse();
  }
  
  function getLatestReading(data) {
    let latest = null;
  
    const dates = Object.keys(data || {}).sort();
  
    for (const date of dates) {
      const times = Object.keys(data[date] || {}).sort();
  
      for (const time of times) {
        const reading = data[date][time];
  
        if (!reading || typeof reading !== "object") continue;
  
        const temperature = toNumber(reading.temperature);
        const humidity = toNumber(reading.humidity);
  
        if (temperature === null && humidity === null) continue;
  
        latest = {
          date,
          time,
          temperature,
          humidity
        };
      }
    }
  
    return latest;
  }
  
  function getReadingsForDate(date) {
    const result = [];
  
    if (!date || !allSensorData[date]) return result;
  
    const dayData = allSensorData[date];
  
    Object.keys(dayData).sort().forEach(time => {
      const reading = dayData[time];
  
      if (!reading || typeof reading !== "object") return;
  
      const temperature = toNumber(reading.temperature);
      const humidity = toNumber(reading.humidity);
  
      if (temperature === null && humidity === null) return;
  
      result.push({
        date,
        time,
        temperature,
        humidity
      });
    });
  
    return result;
  }
  
  // =====================================================
  // DATE SELECTS
  // =====================================================
  
  function populateDateSelects() {
    const dates = getDateList(allSensorData);
  
    [graphDate, historyDate].forEach(select => {
      if (!select) return;
  
      const previousValue = select.value;
  
      select.innerHTML = "";
  
      if (dates.length === 0) {
        const option = document.createElement("option");
        option.value = "";
        option.textContent = "No dates available";
        select.appendChild(option);
        return;
      }
  
      dates.forEach(date => {
        const option = document.createElement("option");
        option.value = date;
        option.textContent = date;
        select.appendChild(option);
      });
  
      select.value = dates.includes(previousValue)
        ? previousValue
        : selectedDate;
    });
  }
  
  // =====================================================
  // CURRENT SENSOR READING
  // =====================================================
  
  function updateCurrentReading() {
    const latest = getLatestReading(allSensorData);
  
    if (!latest) {
      if (currentTemperature) {
        currentTemperature.textContent = "-- °C";
      }
  
      if (currentHumidity) {
        currentHumidity.textContent = "-- %";
      }
  
      return;
    }
  
    if (currentTemperature) {
      currentTemperature.textContent =
        formatNumber(latest.temperature) + " °C";
    }
  
    if (currentHumidity) {
      currentHumidity.textContent =
        formatNumber(latest.humidity) + " %";
    }
  }
  
  // =====================================================
  // GRAPH
  // =====================================================
  
  function updateChart() {
    if (typeof Chart === "undefined") {
      console.error("Chart.js is not loaded.");
      return;
    }
  
    const date = graphDate ? graphDate.value : selectedDate;
    const readings = getReadingsForDate(date);
  
    const canvas = document.getElementById("sensorChart");
  
    if (!canvas) return;
  
    if (sensorChart) {
      sensorChart.destroy();
      sensorChart = null;
    }
  
    sensorChart = new Chart(canvas, {
      type: "line",
  
      data: {
        labels: readings.map(item => item.time),
  
        datasets: [
          {
            label: "Temperature (°C)",
            data: readings.map(item => item.temperature),
            yAxisID: "temperature",
            tension: 0.3,
            borderWidth: 3,
            pointRadius: 3,
            borderColor: "#5ee7ff",
            backgroundColor: "rgba(94,231,255,0.12)"
          },
          {
            label: "Humidity (%)",
            data: readings.map(item => item.humidity),
            yAxisID: "humidity",
            tension: 0.3,
            borderWidth: 3,
            pointRadius: 3,
            borderColor: "#7774ff",
            backgroundColor: "rgba(119,116,255,0.12)"
          }
        ]
      },
  
      options: {
        responsive: true,
        maintainAspectRatio: false,
  
        interaction: {
          mode: "index",
          intersect: false
        },
  
        plugins: {
          legend: {
            labels: {
              color: "#cbd7e7"
            }
          }
        },
  
        scales: {
          x: {
            ticks: { color: "#8192ad" },
            grid: { color: "#202f46" }
          },
  
          temperature: {
            type: "linear",
            position: "left",
            ticks: { color: "#5ee7ff" },
            title: {
              display: true,
              text: "Temperature (°C)",
              color: "#5ee7ff"
            },
            grid: { color: "#202f46" }
          },
  
          humidity: {
            type: "linear",
            position: "right",
            ticks: { color: "#7774ff" },
            title: {
              display: true,
              text: "Humidity (%)",
              color: "#7774ff"
            },
            grid: { drawOnChartArea: false }
          }
        }
      }
    });
  }
  
  // =====================================================
  // SENSOR HISTORY
  // =====================================================
  
  function updateHistory() {
    if (!historyBody) return;
  
    const date = historyDate
      ? historyDate.value
      : selectedDate;
  
    const readings = getReadingsForDate(date);
  
    historyBody.innerHTML = "";
  
    if (readings.length === 0) {
      const row = document.createElement("tr");
      const cell = document.createElement("td");
  
      cell.colSpan = 4;
      cell.textContent = "No sensor data available.";
  
      row.appendChild(cell);
      historyBody.appendChild(row);
  
      if (recordCount) recordCount.textContent = "0 records";
  
      return;
    }
  
    readings.slice().reverse().forEach(reading => {
      const row = document.createElement("tr");
  
      const dateCell = document.createElement("td");
      const timeCell = document.createElement("td");
      const temperatureCell = document.createElement("td");
      const humidityCell = document.createElement("td");
  
      dateCell.textContent = reading.date;
      timeCell.textContent = reading.time;
  
      temperatureCell.textContent =
        formatNumber(reading.temperature) + " °C";
  
      humidityCell.textContent =
        formatNumber(reading.humidity) + " %";
  
      row.append(
        dateCell,
        timeCell,
        temperatureCell,
        humidityCell
      );
  
      historyBody.appendChild(row);
    });
  
    if (recordCount) {
      recordCount.textContent =
        readings.length +
        (readings.length === 1 ? " record" : " records");
    }
  }
  
  // =====================================================
  // UPDATE DASHBOARD
  // =====================================================
  
  function updateDashboard() {
    const dates = getDateList(allSensorData);
  
    if (dates.length === 0) {
      if (currentTemperature) {
        currentTemperature.textContent = "-- °C";
      }
  
      if (currentHumidity) {
        currentHumidity.textContent = "-- %";
      }
  
      populateDateSelects();
      updateChart();
      updateHistory();
  
      return;
    }
  
    if (!selectedDate || !dates.includes(selectedDate)) {
      selectedDate = dates[0];
    }
  
    populateDateSelects();
    updateCurrentReading();
    updateChart();
    updateHistory();
  }
  
  // =====================================================
  // DATE FILTER EVENTS
  // =====================================================
  
  if (graphDate) {
    graphDate.addEventListener("change", function () {
      selectedDate = this.value;
  
      if (historyDate) {
        historyDate.value = selectedDate;
      }
  
      updateChart();
      updateHistory();
    });
  }
  
  if (historyDate) {
    historyDate.addEventListener("change", function () {
      selectedDate = this.value;
  
      if (graphDate) {
        graphDate.value = selectedDate;
      }
  
      updateHistory();
      updateChart();
    });
  }
  
  // =====================================================
  // SHOW / HIDE HISTORY
  // =====================================================
  
  if (toggleHistory && historyContent) {
    toggleHistory.addEventListener("click", function () {
      const hidden = historyContent.classList.toggle("hidden");
  
      toggleHistory.textContent =
        hidden ? "Show History" : "Hide History";
  
      if (!hidden) updateHistory();
    });
  }
  
  // =====================================================
  // LED DISPLAY
  // =====================================================
  
  function updateLedDisplay(channel) {
    const actualState = actualLedStates[channel];
    const manualState = manualLedStates[channel];
  
    const status = document.getElementById(
      `relay${channel}Status`
    );
  
    const button = document.getElementById(
      `relay${channel}Button`
    );
  
    const manualLabel = document.getElementById(
      `relay${channel}Manual`
    );
  
    if (status) {
      status.textContent = actualState ? "ON" : "OFF";
  
      status.className =
        "relay-state " + (actualState ? "on" : "off");
    }
  
    if (button) {
      button.textContent =
        manualState ? "TURN MANUAL OFF" : "TURN MANUAL ON";
    }
  
    if (manualLabel) {
      manualLabel.textContent =
        manualState ? "Manual Setting: ON" : "Manual Setting: OFF";
    }
  }
  
  // =====================================================
  // INDEPENDENT MANUAL LED CONTROL
  // =====================================================
  
  window.toggleLed = async function(channel) {
    if (channel !== 1 && channel !== 2) {
      console.error("Invalid LED channel:", channel);
      return;
    }
  
    if (!authReady) {
      alert("Connecting to Firebase. Please wait.");
      return;
    }
  
    const button = document.getElementById(
      `relay${channel}Button`
    );
  
    if (button) button.disabled = true;
  
    try {
      const newState = !manualLedStates[channel];
  
      const controlRef = ref(
        database,
        `LED_Control/LED${channel}`
      );
  
      await set(controlRef, newState);
  
      console.log(
        `[LED ${channel}] Manual setting: ${newState ? "ON" : "OFF"}`
      );
  
    } catch (error) {
      console.error("[LED CONTROL ERROR]", error);
  
      alert(
        "Unable to control LED. Please check Firebase connection."
      );
  
    } finally {
      if (button) button.disabled = false;
    }
  };
  
  // =====================================================
  // INITIAL MESSAGE
  // =====================================================
  
  console.log("====================================");
  console.log("LEA ACTIVITY 7");
  console.log("DHT11 + PIR + TWO INDEPENDENT LEDs");
  console.log("Firebase monitoring initialized.");
  console.log("====================================");
  