#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <algorithm>
#include <vector>

// Access Point credentials
const char* ap_ssid = "ESP32_UltrasonicTester";
const char* ap_password = "ultrasonic123";

// Ultrasonic sensor pins
#define TRIG_PIN 6
#define ECHO_PIN 7

// Web server
WebServer server(80);

// Simplified configuration
struct SensorConfig {
  int numReadings = 50;           // Number of readings for statistical analysis
  int delayBetweenReads = 100;    // Delay between readings (ms)
  float offsetCorrection = 0.0;   // Distance offset correction (cm)
  int triggerPulseWidth = 10;     // Trigger pulse width (microseconds)
  int timeoutDuration = 30000;    // Echo timeout (microseconds)
  String testName = "test";       // Name for the test (used in filename)
};

SensorConfig config;

// Data storage
std::vector<float> lastReadings;

// Basic statistics
struct Statistics {
  float mean = 0;
  float stdDev = 0;
  float minVal = 0;
  float maxVal = 0;
  int validReadings = 0;
  float skewness = 0;     // For bias detection
  float kurtosis = 0;     // For distribution shape
};

Statistics lastStats;

void setup() {
  Serial.begin(115200);
  
  // Initialize pins
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  
  // Setup Access Point
  WiFi.softAP(ap_ssid, ap_password);
  IPAddress IP = WiFi.softAPIP();
  
  Serial.println("ESP32 Ultrasonic Tester Ready!");
  Serial.println("Connect to: ESP32_UltrasonicTester");
  Serial.println("Password: ultrasonic123");
  Serial.println("Navigate to: http://192.168.4.1");
  
  // Setup web server routes
  server.on("/", handleRoot);
  server.on("/readings", HTTP_GET, handleGetReadings);
  server.on("/config", HTTP_GET, handleGetConfig);
  server.on("/config", HTTP_POST, handleUpdateConfig);
  server.on("/download", HTTP_GET, handleDownload);
  
  server.begin();
}

void loop() {
  server.handleClient();
  delay(10);
}

float readDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(config.triggerPulseWidth);
  digitalWrite(TRIG_PIN, LOW);
  
  long duration = pulseIn(ECHO_PIN, HIGH, config.timeoutDuration);
  
  if (duration == 0) {
    return -1; // Invalid reading
  }
  
  return (duration * 0.034 / 2) + config.offsetCorrection;
}

std::vector<float> takeMultipleReadings() {
  std::vector<float> readings;
  
  for (int i = 0; i < config.numReadings; i++) {
    float distance = readDistance();
    if (distance > 0) {
      readings.push_back(distance);
    }
    delay(config.delayBetweenReads);
  }
  
  return readings;
}

Statistics calculateStats(const std::vector<float>& readings) {
  Statistics stats;
  
  if (readings.empty()) return stats;
  
  stats.validReadings = readings.size();
  
  // Mean
  float sum = 0;
  for (float val : readings) sum += val;
  stats.mean = sum / readings.size();
  
  // Standard deviation, skewness, kurtosis
  float variance = 0;
  float skew_sum = 0;
  float kurt_sum = 0;
  
  for (float val : readings) {
    float diff = val - stats.mean;
    variance += diff * diff;
    skew_sum += diff * diff * diff;
    kurt_sum += diff * diff * diff * diff;
  }
  
  stats.stdDev = sqrt(variance / readings.size());
  
  if (stats.stdDev > 0) {
    stats.skewness = (skew_sum / readings.size()) / pow(stats.stdDev, 3);
    stats.kurtosis = (kurt_sum / readings.size()) / pow(stats.stdDev, 4) - 3; // Excess kurtosis
  }
  
  // Min/Max
  stats.minVal = *std::min_element(readings.begin(), readings.end());
  stats.maxVal = *std::max_element(readings.begin(), readings.end());
  
  return stats;
}
void handleRoot() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<title>ESP32 Ultrasonic Distribution Tester</title>";
  html += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">";
  html += "<style>";
  html += "body { font-family: Arial, sans-serif; margin: 20px; background-color: #f0f0f0; }";
  html += ".container { max-width: 800px; margin: 0 auto; background: white; padding: 20px; border-radius: 10px; }";
  html += ".section { background: #f8f9fa; padding: 15px; margin: 15px 0; border-radius: 5px; }";
  html += "input, button { padding: 8px; margin: 5px; border-radius: 4px; border: 1px solid #ddd; }";
  html += "button { background: #007bff; color: white; cursor: pointer; }";
  html += "button:hover { background: #0056b3; }";
  html += "table { width: 100%; border-collapse: collapse; margin: 10px 0; }";
  html += "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }";
  html += "th { background-color: #f2f2f2; }";
  html += ".gaussian { color: green; font-weight: bold; }";
  html += ".biased { color: red; font-weight: bold; }";
  html += ".normal { color: blue; font-weight: bold; }";
  html += "</style></head><body>";
  
  html += "<div class=\"container\">";
  html += "<h1>ESP32 Ultrasonic Distribution Tester</h1>";
  
  // Configuration section
  html += "<div class=\"section\">";
  html += "<h3>Test Configuration</h3>";
  html += "<table>";
  html += "<tr><td>Test Name:</td><td><input type=\"text\" id=\"testName\" value=\"test\" placeholder=\"test_name\"></td></tr>";
  html += "<tr><td>Number of Readings:</td><td><input type=\"number\" id=\"numReadings\" value=\"50\" min=\"10\" max=\"500\"></td></tr>";
  html += "<tr><td>Delay Between Reads (ms):</td><td><input type=\"number\" id=\"delayBetweenReads\" value=\"100\" min=\"10\" max=\"2000\"></td></tr>";
  html += "<tr><td>Offset Correction (cm):</td><td><input type=\"number\" id=\"offsetCorrection\" value=\"0\" step=\"0.1\"></td></tr>";
  html += "<tr><td>Trigger Pulse Width (μs):</td><td><input type=\"number\" id=\"triggerPulseWidth\" value=\"10\" min=\"2\" max=\"50\"></td></tr>";
  html += "<tr><td>Timeout Duration (μs):</td><td><input type=\"number\" id=\"timeoutDuration\" value=\"30000\" min=\"1000\" max=\"100000\"></td></tr>";
  html += "</table>";
  html += "<button onclick=\"updateConfig()\">Update Configuration</button>";
  html += "<button onclick=\"loadConfig()\">Load Current Config</button>";
  html += "</div>";
  
  // Testing section
  html += "<div class=\"section\">";
  html += "<h3>Run Test</h3>";
  html += "<button onclick=\"takeReadings()\" style=\"font-size: 16px; padding: 12px 24px;\">Start Statistical Test</button>";
  html += "<div id=\"progress\" style=\"margin-top: 10px;\"></div>";
  html += "</div>";
  
  // Results section
  html += "<div class=\"section\">";
  html += "<h3>Statistical Analysis</h3>";
  html += "<div id=\"stats\"></div>";
  html += "<div id=\"downloadSection\" style=\"display:none; margin-top: 15px; padding: 15px; background: #e8f4f8; border-radius: 5px;\">";
  html += "<h4>Download Results</h4>";
  html += "<label>Filename: </label>";
  html += "<input type=\"text\" id=\"downloadFilename\" placeholder=\"my_test\" style=\"width: 200px;\">";
  html += "<span>.csv</span>";
  html += "<br><br>";
  html += "<button onclick=\"downloadData()\" style=\"background: #28a745;\">Download CSV File</button>";
  html += "</div>";
  html += "</div>";
  
  html += "<div id=\"status\" style=\"margin-top: 20px; padding: 10px; border-radius: 5px;\"></div>";
  html += "</div>";

  // JavaScript - Fixed and properly formatted
  html += "<script>";
  
  // Load configuration function
  html += "function loadConfig() {";
  html += "  fetch('/config')";
  html += "    .then(r => r.json())";
  html += "    .then(config => {";
  html += "      document.getElementById('testName').value = config.testName;";
  html += "      document.getElementById('numReadings').value = config.numReadings;";
  html += "      document.getElementById('delayBetweenReads').value = config.delayBetweenReads;";
  html += "      document.getElementById('offsetCorrection').value = config.offsetCorrection;";
  html += "      document.getElementById('triggerPulseWidth').value = config.triggerPulseWidth;";
  html += "      document.getElementById('timeoutDuration').value = config.timeoutDuration;";
  html += "    })";
  html += "    .catch(err => showStatus('Error loading config: ' + err.message, 'biased'));";
  html += "}";

  // Update configuration function
  html += "function updateConfig() {";
  html += "  const config = {";
  html += "    testName: document.getElementById('testName').value,";
  html += "    numReadings: parseInt(document.getElementById('numReadings').value),";
  html += "    delayBetweenReads: parseInt(document.getElementById('delayBetweenReads').value),";
  html += "    offsetCorrection: parseFloat(document.getElementById('offsetCorrection').value),";
  html += "    triggerPulseWidth: parseInt(document.getElementById('triggerPulseWidth').value),";
  html += "    timeoutDuration: parseInt(document.getElementById('timeoutDuration').value)";
  html += "  };";
  html += "  fetch('/config', {";
  html += "    method: 'POST',";
  html += "    headers: { 'Content-Type': 'application/json' },";
  html += "    body: JSON.stringify(config)";
  html += "  })";
  html += "  .then(() => showStatus('Configuration updated', 'normal'))";
  html += "  .catch(err => showStatus('Error updating config: ' + err.message, 'biased'));";
  html += "}";

  // Take readings function - FIXED
  html += "function takeReadings() {";
  html += "  showStatus('Taking readings...', 'normal');";
  html += "  document.getElementById('progress').innerHTML = 'Testing in progress...';";
  html += "  ";
  html += "  fetch('/readings')";
  html += "    .then(r => r.json())";
  html += "    .then(data => {";
  html += "      displayStats(data.stats);";
  html += "      document.getElementById('downloadSection').style.display = 'block';";
  html += "      document.getElementById('downloadFilename').value = document.getElementById('testName').value || 'ultrasonic_test';";
  html += "      document.getElementById('progress').innerHTML = 'Test completed!';";
  html += "      showStatus('Test completed successfully', 'gaussian');";
  html += "    })";
  html += "    .catch(err => {";
  html += "      document.getElementById('progress').innerHTML = 'Test failed!';";
  html += "      showStatus('Error during test: ' + err.message, 'biased');";
  html += "    });";
  html += "}";

  // Display statistics function
  html += "function displayStats(stats) {";
  html += "  let distributionAnalysis = '';";
  html += "  if (Math.abs(stats.skewness) < 0.5 && Math.abs(stats.kurtosis) < 0.5) {";
  html += "    distributionAnalysis = '<span class=\"gaussian\">Likely Gaussian (Normal) Distribution</span>';";
  html += "  } else if (Math.abs(stats.skewness) > 1.0) {";
  html += "    distributionAnalysis = '<span class=\"biased\">Significantly Biased Distribution</span>';";
  html += "  } else {";
  html += "    distributionAnalysis = '<span class=\"normal\">Moderately Non-Gaussian</span>';";
  html += "  }";
  
  html += "  document.getElementById('stats').innerHTML = `";
  html += "    <table>";
  html += "      <tr><th>Statistic</th><th>Value</th><th>Interpretation</th></tr>";
  html += "      <tr><td>Valid Readings</td><td>${stats.validReadings}</td><td>-</td></tr>";
  html += "      <tr><td>Mean Distance</td><td>${stats.mean.toFixed(3)} cm</td><td>Center of distribution</td></tr>";
  html += "      <tr><td>Standard Deviation</td><td>${stats.stdDev.toFixed(3)} cm</td><td>Measurement precision</td></tr>";
  html += "      <tr><td>Range</td><td>${(stats.maxVal - stats.minVal).toFixed(3)} cm</td><td>Min: ${stats.minVal.toFixed(2)}, Max: ${stats.maxVal.toFixed(2)}</td></tr>";
  html += "      <tr><td>Skewness</td><td>${stats.skewness.toFixed(3)}</td><td>${Math.abs(stats.skewness) < 0.5 ? 'Symmetric' : Math.abs(stats.skewness) < 1.0 ? 'Moderate bias' : 'High bias'}</td></tr>";
  html += "      <tr><td>Kurtosis (excess)</td><td>${stats.kurtosis.toFixed(3)}</td><td>${Math.abs(stats.kurtosis) < 0.5 ? 'Normal tail' : stats.kurtosis > 0 ? 'Heavy tails' : 'Light tails'}</td></tr>";
  html += "      <tr><td><strong>Distribution Type</strong></td><td colspan=\"2\">${distributionAnalysis}</td></tr>";
  html += "    </table>";
  html += "    <h4>Statistical Notes:</h4>";
  html += "    <ul>";
  html += "      <li><strong>Skewness:</strong> Measures asymmetry. |skew| < 0.5 = symmetric, |skew| > 1.0 = highly skewed</li>";
  html += "      <li><strong>Kurtosis:</strong> Measures tail heaviness. |kurt| < 0.5 = normal, kurt > 0 = heavy tails</li>";
  html += "      <li><strong>Gaussian test:</strong> Both |skewness| < 0.5 AND |kurtosis| < 0.5 suggests normal distribution</li>";
  html += "    </ul>";
  html += "  `;";
  html += "}";

  // Download function
  html += "function downloadData() {";
  html += "  let filename = document.getElementById('downloadFilename').value.trim();";
  html += "  if (!filename) {";
  html += "    showStatus('Please enter a filename', 'biased');";
  html += "    return;";
  html += "  }";
  html += "  filename = filename.replace(/\\.[^/.]+$/, '').replace(/[^a-zA-Z0-9_-]/g, '_');";
  html += "  window.open('/download?name=' + encodeURIComponent(filename));";
  html += "  showStatus('Download started: ' + filename + '.csv', 'gaussian');";
  html += "}";

  // Status display function
  html += "function showStatus(message, type) {";
  html += "  const statusDiv = document.getElementById('status');";
  html += "  statusDiv.innerHTML = message;";
  html += "  statusDiv.className = type;";
  html += "}";

  // Initialize on page load
  html += "window.onload = function() {";
  html += "  loadConfig();";
  html += "};";
  
  html += "</script>";
  html += "</body></html>";
  
  server.send(200, "text/html", html);
}

void handleGetReadings() {
  lastReadings = takeMultipleReadings();
  lastStats = calculateStats(lastReadings);
  
  DynamicJsonDocument doc(2048);
  
  JsonObject stats = doc.createNestedObject("stats");
  stats["mean"] = lastStats.mean;
  stats["stdDev"] = lastStats.stdDev;
  stats["minVal"] = lastStats.minVal;
  stats["maxVal"] = lastStats.maxVal;
  stats["validReadings"] = lastStats.validReadings;
  stats["skewness"] = lastStats.skewness;
  stats["kurtosis"] = lastStats.kurtosis;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleGetConfig() {
  DynamicJsonDocument doc(512);
  doc["testName"] = config.testName;
  doc["numReadings"] = config.numReadings;
  doc["delayBetweenReads"] = config.delayBetweenReads;
  doc["offsetCorrection"] = config.offsetCorrection;
  doc["triggerPulseWidth"] = config.triggerPulseWidth;
  doc["timeoutDuration"] = config.timeoutDuration;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleUpdateConfig() {
  if (server.hasArg("plain")) {
    DynamicJsonDocument doc(512);
    deserializeJson(doc, server.arg("plain"));
    
    config.testName = doc["testName"].as<String>();
    config.numReadings = doc["numReadings"];
    config.delayBetweenReads = doc["delayBetweenReads"];
    config.offsetCorrection = doc["offsetCorrection"];
    config.triggerPulseWidth = doc["triggerPulseWidth"];
    config.timeoutDuration = doc["timeoutDuration"];
    
    server.send(200, "application/json", "{\"status\":\"success\"}");
  } else {
    server.send(400, "application/json", "{\"status\":\"error\"}");
  }
}

void handleDownload() {
  String testName = server.arg("name");
  if (testName == "") testName = "ultrasonic_test";
  
  // Generate timestamp
  unsigned long timestamp = millis();
  String filename = testName + "_" + String(timestamp) + ".csv";
  
  String csv = "reading_number,distance_cm,config_readings,config_delay_ms,config_offset_cm,mean,std_dev,skewness,kurtosis\n";
  
  for (int i = 0; i < lastReadings.size(); i++) {
    csv += String(i + 1) + ",";
    csv += String(lastReadings[i], 3) + ",";
    csv += String(config.numReadings) + ",";
    csv += String(config.delayBetweenReads) + ",";
    csv += String(config.offsetCorrection, 3) + ",";
    csv += String(lastStats.mean, 3) + ",";
    csv += String(lastStats.stdDev, 3) + ",";
    csv += String(lastStats.skewness, 3) + ",";
    csv += String(lastStats.kurtosis, 3) + "\n";
  }
  
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + filename + "\"");
  server.send(200, "text/csv", csv);
}