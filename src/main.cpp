#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "secrets.h"

static constexpr char ENDPOINT_URL[] = "http://10.1.85.55:8000/ctop/listener";
static constexpr char DEFAULT_NODE_NAME[] = "WM-WD-VN00-00";
static constexpr char PARENT_ID[] = "ctop";
static constexpr char SUBSCRIPTION_PREFIX[] = "Mobius/AE-WM/";
static constexpr char SUBSCRIPTION_SUFFIX[] = "/Data";
static constexpr uint8_t MAX_SCENARIOS = 30;

struct FaultScenario {  
  String id;
  String field;
  String value;
};

static WebServer server(80);
static Preferences preferences;
static JsonDocument configuration;
static String listenerUrl = ENDPOINT_URL;
static String nodeName = DEFAULT_NODE_NAME;

static const char DASHBOARD_HTML[] PROGMEM = R"html(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Fault Scenario Console</title>
  <style>
    :root{color-scheme:light;--ink:#17231f;--muted:#64716a;--line:#d8dfd9;--paper:#f4f6f1;--panel:#fff;--green:#176d52;--green-dark:#10543e;--coral:#bd503b;--soft:#e6eee8;--focus:#b9daca}
    *{box-sizing:border-box}body{margin:0;background:linear-gradient(135deg,#edf2eb 0%,#f7f7f1 58%,#f0e9df 100%);color:var(--ink);font:15px/1.45 "Trebuchet MS",Verdana,sans-serif;min-height:100vh}
    header{background:#173c31;color:#f6f5ea;padding:24px clamp(18px,5vw,64px);display:flex;align-items:end;justify-content:space-between;gap:20px;border-bottom:5px solid #d88a5a}
    h1{font-size:clamp(24px,4vw,36px);line-height:1.05;margin:0;font-family:Georgia,"Times New Roman",serif;font-weight:600;letter-spacing:0}
    header p{margin:8px 0 0;color:#d4e0d7;font-size:14px}.device{font-size:12px;color:#d4e0d7;text-align:right;white-space:nowrap}
    main{max-width:1120px;margin:26px auto;padding:0 18px 40px;display:grid;gap:18px}
    section{background:var(--panel);border:1px solid var(--line);border-radius:6px;padding:20px 22px;box-shadow:0 8px 24px #203b2c0a}
    h2{margin:0 0 16px;font:600 19px/1.2 Georgia,"Times New Roman",serif;letter-spacing:0}
    .settings{display:grid;grid-template-columns:minmax(180px,1.2fr) minmax(180px,1fr) auto;align-items:end;gap:14px}
    label{display:grid;gap:6px;color:#45534b;font-size:12px;font-weight:700}
    input{width:100%;height:40px;padding:8px 10px;border:1px solid #c5d0c8;border-radius:4px;background:#fff;color:var(--ink);font:14px "Trebuchet MS",Verdana,sans-serif}
    input:focus{outline:3px solid var(--focus);border-color:var(--green)}
    button{min-height:38px;border:0;border-radius:4px;padding:9px 14px;background:var(--green);color:white;font-weight:700;font-size:13px;cursor:pointer}
    button:hover{background:var(--green-dark)}button.secondary{background:#e8eee9;color:#214436;border:1px solid #cdd9d0}button.secondary:hover{background:#dce8df}button.danger{background:#fff1ed;color:#983b2d;border:1px solid #edc7bc}button.danger:hover{background:#ffe5dd}
    .section-head{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:12px}.section-head h2{margin:0}
    .table-head,.scenario-row{display:grid;grid-template-columns:minmax(120px,1fr) minmax(140px,1.2fr) minmax(150px,1.4fr) 76px;gap:10px;align-items:end}
    .table-head{padding:9px 10px;background:#edf2ed;color:#516057;font-size:11px;text-transform:uppercase;font-weight:700}
    .scenario-row{padding:10px;border-bottom:1px solid #e8ede8}.scenario-row:last-child{border-bottom:0}.scenario-row button{width:100%}
    .actions{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:16px}.actions select{height:38px;min-width:220px;padding:6px 9px;border:1px solid #c5d0c8;border-radius:4px;background:white;color:var(--ink);font:14px "Trebuchet MS",Verdana,sans-serif}
    .status{min-height:22px;margin:12px 0 0;color:var(--muted);font-size:13px}.status.error{color:#a53627}.status.ok{color:#176d52}
    .note{margin:0;color:var(--muted);font-size:13px}.empty{padding:20px;text-align:center;color:var(--muted);border:1px dashed #cbd6ce;border-radius:4px}
    @media(max-width:720px){header{align-items:flex-start;flex-direction:column}.device{text-align:left}.settings{grid-template-columns:1fr}.settings button{grid-column:1/-1}.table-head{display:none}.scenario-row{grid-template-columns:1fr 1fr}.scenario-row label:nth-child(3){grid-column:1/-1}.scenario-row button{grid-column:1/-1}.actions select{flex:1;min-width:180px}}
  </style>
</head>
<body>
  <header>
    <div><h1>Fault Scenario Console</h1><p>Configure simulated sensor readings and send them to the listener.</p></div>
    <div class="device">ESP32 local dashboard<br><span id="device-state">Loading configuration...</span></div>
  </header>
  <main>
    <section>
      <h2>Listener</h2>
      <div class="settings">
        <label>Listener POST URL<input id="endpoint" type="url" spellcheck="false" placeholder="http://host:port/ctop/listener"></label>
        <label>Registered node name<input id="node-name" type="text" spellcheck="false" placeholder="WM-WD-VN00-00"></label>
        <button id="save" type="button">Save configuration</button>
      </div>
      <p class="status" id="status" role="status">Settings are stored on this ESP32.</p>
    </section>
    <section>
      <div class="section-head"><h2>Scenarios</h2><button class="secondary" id="add" type="button">＋ Add scenario</button></div>
      <p class="note">Each event changes one field in the JSON object inside <code>con</code>. Supported fields: temperature, tds_voltage, uncompensated_tds_value, compensated_tds_value.</p>
      <div class="table-head"><span>Scenario ID</span><span>Field name</span><span>Injected value</span><span></span></div>
      <div id="rows"></div>
      <div class="actions"><select id="send-choice" aria-label="Scenario to send"></select><button id="send" type="button">Send selected now</button></div>
    </section>
    <section>
      <h2>Recent result</h2><p class="status" id="result">No manual send yet.</p>
    </section>
  </main>
  <script>
    const rows=document.querySelector('#rows'), statusEl=document.querySelector('#status'), resultEl=document.querySelector('#result');
    function showStatus(message, bad=false){statusEl.textContent=message;statusEl.className='status '+(bad?'error':'ok')}
    function addRow(item={id:'SCENARIO-01',field:'temperature',value:'NaN'}){
      const row=document.createElement('div');row.className='scenario-row';
      for(const [name,title,placeholder] of [['id','Scenario ID','AQ-TEMP-01'],['field','Field name','temperature'],['value','Injected value','NaN']]){
        const label=document.createElement('label');label.textContent=title;
        const input=document.createElement('input');input.dataset.key=name;input.value=item[name]??'';input.placeholder=placeholder;input.maxLength=80;label.append(input);row.append(label);
      }
      const remove=document.createElement('button');remove.type='button';remove.className='danger';remove.textContent='Remove';remove.onclick=()=>{row.remove();refreshChoices()};row.append(remove);rows.append(row);refreshChoices();
    }
    function readRows(){return [...rows.querySelectorAll('.scenario-row')].map(row=>Object.fromEntries([...row.querySelectorAll('input')].map(input=>[input.dataset.key,input.value.trim()])))}
    function refreshChoices(){const select=document.querySelector('#send-choice'),previous=select.value;select.replaceChildren();readRows().forEach((item,index)=>{const option=document.createElement('option');option.value=index;option.textContent=`${item.id||'(unnamed)'} · ${item.field}=${item.value}`;select.append(option)});if([...select.options].some(option=>option.value===previous))select.value=previous;document.querySelector('#send').disabled=!select.options.length}
    async function loadConfig(){try{const response=await fetch('/api/config');if(!response.ok)throw Error('Could not load configuration');const config=await response.json();document.querySelector('#endpoint').value=config.listenerUrl;document.querySelector('#node-name').value=config.nodeName;rows.replaceChildren();(config.scenarios||[]).forEach(addRow);refreshChoices();document.querySelector('#device-state').textContent=`Connected to Wi-Fi · ${location.host}`}catch(error){showStatus(error.message,true)}}
    document.querySelector('#add').onclick=()=>addRow();
    document.querySelector('#save').onclick=async()=>{const config={listenerUrl:document.querySelector('#endpoint').value.trim(),nodeName:document.querySelector('#node-name').value.trim(),scenarios:readRows()};try{const response=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(config)});const result=await response.json();if(!response.ok)throw Error(result.error||'Save failed');showStatus('Saved on the ESP32. Nothing sends until you press Send selected now.');refreshChoices()}catch(error){showStatus(error.message,true)}};
    document.querySelector('#send').onclick=async()=>{const index=Number(document.querySelector('#send-choice').value),scenario=readRows()[index];if(!scenario)return;try{const response=await fetch('/api/send',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({scenario})});const result=await response.json();if(!response.ok){const detail=result.httpStatus!==undefined?`Listener HTTP ${result.httpStatus}${result.response?` · ${result.response}`:''}`:(result.error||`Dashboard HTTP ${response.status}`);resultEl.textContent=`${result.scenarioId||scenario.id}: ${detail}`;resultEl.className='status error';return}resultEl.textContent=`${result.scenarioId}: Listener HTTP ${result.httpStatus}${result.response?` · ${result.response}`:''}`;resultEl.className='status '+(result.ok?'ok':'error')}catch(error){resultEl.textContent=error.message;resultEl.className='status error'}};
    loadConfig();
  </script>
</body>
</html>
)html";

static String randomNumber(float minimum, float maximum, uint8_t decimals) {
  const float value = minimum + (maximum - minimum) * (random(0, 10001) / 10000.0f);
  char buffer[20];
  snprintf(buffer, sizeof(buffer), "%.*f", decimals, value);
  return String(buffer);
}

static void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  const uint32_t startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 20000) {
    Serial.print('.');
    delay(500);
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected; IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi connection timed out; will retry.");
  }
}

static void setSensorValue(JsonObject sensorData, const char *field, double normalValue,
                           const FaultScenario &scenario) {
  if (scenario.field != field) {
    sensorData[field] = normalValue;
    return;
  }

  if (scenario.value.equalsIgnoreCase("null")) {
    sensorData[field] = nullptr;
    return;
  }
  if (scenario.value.equalsIgnoreCase("nan")) {
    sensorData[field] = serialized("NaN");
    return;
  }

  char *end = nullptr;
  const double injectedValue = strtod(scenario.value.c_str(), &end);
  if (end != scenario.value.c_str() && *end == '\0' && isfinite(injectedValue)) {
    sensorData[field] = injectedValue;
  } else {
    sensorData[field] = scenario.value;
  }
}

static int postScenario(const FaultScenario &scenario, String &responseBody) {
  JsonDocument sensorDataDocument;
  JsonObject sensorData = sensorDataDocument.to<JsonObject>();
  setSensorValue(sensorData, "temperature", randomNumber(20.0f, 35.0f, 1).toFloat(), scenario);
  setSensorValue(sensorData, "tds_voltage", randomNumber(0.5f, 2.5f, 2).toFloat(), scenario);
  setSensorValue(sensorData, "uncompensated_tds_value", randomNumber(100.0f, 800.0f, 1).toFloat(), scenario);
  setSensorValue(sensorData, "compensated_tds_value", randomNumber(90.0f, 750.0f, 1).toFloat(), scenario);

  String sensorDataJson;
  serializeJson(sensorDataDocument, sensorDataJson);
  Serial.printf("Selected fault scenario: %s, field=%s, injected=%s\n",
                scenario.id.c_str(), scenario.field.c_str(), scenario.value.c_str());
  Serial.print("Generated sensor data: ");
  Serial.println(sensorDataJson);

  JsonDocument payloadDocument;
  JsonObject signal = payloadDocument["m2m:sgn"].to<JsonObject>();
  const String subscriptionUrl = String(SUBSCRIPTION_PREFIX) + nodeName + SUBSCRIPTION_SUFFIX;
  signal["sur"] = subscriptionUrl;
  JsonObject notification = signal["nev"].to<JsonObject>();
  JsonObject representation = notification["rep"].to<JsonObject>();
  JsonObject contentInstance = representation["m2m:cin"].to<JsonObject>();
  contentInstance["con"] = sensorDataJson;
  notification["net"] = 3;

  String payload;
  serializeJson(payloadDocument, payload);
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  Serial.printf("Posting scenario %s to %s\n", scenario.id.c_str(), listenerUrl.c_str());
  Serial.printf("Subscription URL: %s\n", subscriptionUrl.c_str());
  Serial.println(payload);
  if (!http.begin(listenerUrl)) {
    responseBody = "Could not initialize HTTP client for " + listenerUrl;
    Serial.println(responseBody);
    return -1;
  }
  http.addHeader("Content-Type", "application/json");
  const int status = http.POST(payload);
  responseBody = status > 0 ? http.getString() : http.errorToString(status);
  http.end();

  Serial.printf("HTTP response status: %d\n", status);
  Serial.print("HTTP response body: ");
  Serial.println(responseBody);
  if (responseBody.length() > 0) {
    Serial.println(responseBody);
  }
  return status;
}

static bool readScenario(JsonVariantConst source, FaultScenario &scenario) {
  scenario.id = source["id"] | "";
  scenario.field = source["field"] | "";
  scenario.value = source["value"] | "";
  static const char *sensorFields[] = {
      "temperature", "tds_voltage", "uncompensated_tds_value", "compensated_tds_value"};
  bool supportedField = false;
  for (const char *sensorField : sensorFields) {
    if (scenario.field == sensorField) {
      supportedField = true;
      break;
    }
  }
  return scenario.id.length() > 0 && supportedField && scenario.value.length() > 0;
}

static void handleGetConfig() {
  String response;
  serializeJson(configuration, response);
  server.send(200, "application/json", response);
}

static void handleSaveConfig() {
  JsonDocument incoming;
  const DeserializationError error = deserializeJson(incoming, server.arg("plain"));
  if (error) {
    server.send(400, "application/json", "{\"error\":\"Invalid JSON configuration\"}");
    return;
  }

  JsonArray scenarios = incoming["scenarios"].as<JsonArray>();
  String requestedUrl = incoming["listenerUrl"] | "";
  String requestedNodeName = incoming["nodeName"] | "";
  if (scenarios.isNull() || scenarios.size() > MAX_SCENARIOS || !requestedUrl.startsWith("http://") ||
      requestedUrl.indexOf("/docs") >= 0 || requestedUrl.indexOf('#') >= 0 ||
      !requestedUrl.endsWith("/ctop/listener") || requestedNodeName.length() == 0 ||
      requestedNodeName.indexOf('/') >= 0) {
    server.send(400, "application/json", "{\"error\":\"Set a node name without slashes, use the POST URL ending in /ctop/listener, and add at most 30 scenarios\"}");
    return;
  }
  for (JsonVariant scenarioValue : scenarios) {
    FaultScenario scenario;
    if (!readScenario(scenarioValue, scenario)) {
      server.send(400, "application/json", "{\"error\":\"Every scenario needs an ID, field, and value\"}");
      return;
    }
  }

  String stored;
  serializeJson(incoming, stored);
  if (stored.length() > 1800) {
    server.send(413, "application/json", "{\"error\":\"Configuration is too large to store on the ESP32\"}");
    return;
  }
  preferences.begin("faultdash", false);
  const size_t written = preferences.putString("config", stored);
  preferences.end();
  if (written == 0) {
    server.send(507, "application/json", "{\"error\":\"Could not save configuration to ESP32 storage\"}");
    return;
  }
  configuration = incoming;
  listenerUrl = requestedUrl;
  nodeName = requestedNodeName;
  server.send(200, "application/json", "{\"saved\":true}");
}

static void handleSendNow() {
  JsonDocument request;
  if (deserializeJson(request, server.arg("plain"))) {
    server.send(400, "application/json", "{\"error\":\"Invalid request\"}");
    return;
  }
  FaultScenario scenario;
  if (!readScenario(request["scenario"], scenario)) {
    server.send(400, "application/json", "{\"error\":\"Selected scenario must have an ID, field, and value\"}");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    server.send(503, "application/json", "{\"error\":\"ESP32 is not connected to Wi-Fi\"}");
    return;
  }

  String responseBody;
  const int status = postScenario(scenario, responseBody);
  JsonDocument response;
  response["ok"] = status >= 200 && status < 300;
  response["scenarioId"] = scenario.id;
  response["httpStatus"] = status;
  response["response"] = responseBody;
  String responseJson;
  serializeJson(response, responseJson);
  server.send(status >= 200 && status < 300 ? 200 : 502, "application/json", responseJson);
}

static void loadConfiguration() {
  preferences.begin("faultdash", true);
  const String saved = preferences.getString("config", "");
  preferences.end();

  if (saved.length() == 0 || deserializeJson(configuration, saved)) {
    configuration.clear();
    configuration["listenerUrl"] = ENDPOINT_URL;
    configuration["scenarios"].to<JsonArray>();
  }
  listenerUrl = configuration["listenerUrl"] | ENDPOINT_URL;
  nodeName = configuration["nodeName"] | DEFAULT_NODE_NAME;
  if (nodeName.isEmpty() || nodeName == "esp32-air-water-node") {
    nodeName = DEFAULT_NODE_NAME;
  }
  configuration["nodeName"] = nodeName;

  String updatedConfig;
  serializeJson(configuration, updatedConfig);
  preferences.begin("faultdash", false);
  preferences.putString("config", updatedConfig);
  preferences.end();
}

static void startDashboard() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", DASHBOARD_HTML); });
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_POST, handleSaveConfig);
  server.on("/api/send", HTTP_POST, handleSendNow);
  server.begin();
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  loadConfiguration();
  connectWiFi();
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  startDashboard();
  Serial.println("Scenario dashboard started.");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Open dashboard at http://");
    Serial.println(WiFi.localIP());
  }
}

void loop() {
  server.handleClient();
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }
  delay(2);
}