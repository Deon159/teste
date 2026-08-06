#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "time.h"

// ===== WIFI =====
#define WIFI_SSID "AcessoNegado_NobreFibra_2G"
#define WIFI_PASSWORD "08288603"
IPAddress local_IP(192, 168, 100, 177);
IPAddress gateway(192, 168, 100, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(8,8,8,8);

WiFiServer server(8070);

// ===== FIREBASE =====
#define API_KEY "AIzaSyAaY0qvs6A-ccfmOeykbPUGWotkLjXRizU"
#define DATABASE_URL "https://esp32-e636b-default-rtdb.firebaseio.com/"

// ===== PINO =====
#define PIN_1 16
#define PIN_2 17
#define PIN_3 18
#define PIN_4 19
#define PIN_5 14
#define PIN_6 27
#define PIN_7 33
#define PIN_8 32
#define BOTAO_BOOT 0

const int PINOS[] = {PIN_1, PIN_2, PIN_3, PIN_4, PIN_5, PIN_6, PIN_7, PIN_8};
const char* NOMES[] = {"botao1", "botao2", "botao3", "botao4", "botao5", "botao6", "botao7", "botao8"};
bool estados[8] = {true, false, false, false, false, false, false, false};
bool tudo = false;

volatile bool reiniciar = false;

int menorHeap = 100000;
int Stream_timeout = 0;

int tentativasReconexao = 0;
int reconexoesSucesso = 0;

unsigned long ultimoEventoStream = 0;
unsigned long s = 0;

FirebaseData fbdo;
FirebaseData stream;
FirebaseAuth auth;
FirebaseConfig config;
FirebaseJson statusJson;

// ========================
// Conectar WIFI
// ========================
void conectarWiFi() {
  WiFi.config(local_IP, gateway, subnet, dns);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectando WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }

  WiFi.setSleep(false);

  Serial.println("\nWiFi conectado!");
}

// ========================
// Configurar Hora - NTP (CORREÇÃO SSL)
// ========================
void configurarHora() {
  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  Serial.print("Sincronizando hora");
  time_t now = time(nullptr);

  while (now < 100000) {
    Serial.print(".");
    delay(500);
    now = time(nullptr);
  }

  Serial.println("\nHora sincronizada!");
}

// ========================
// FIREBASE
// ========================
void iniciarFirebase() {
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  auth.user.email = "teste@teste.com";
  auth.user.password = "123456";

  Firebase.begin(&config, &auth);

  Firebase.reconnectWiFi(true);

  fbdo.setBSSLBufferSize(4096 , 1024);
  stream.setBSSLBufferSize(4096 , 1024);

  Serial.println("Firebase conectado!");
}

// =========================
// ATUALIZA PINOS
// =========================
void aplicarEstados() {
  for (int i = 0; i < 8; i++) {
    digitalWrite(PINOS[i], estados[i] ? LOW : HIGH);
  }
}

// =========================
// DETECTA MUDANÇA
// =========================
void streamCallback(FirebaseStream data) {

  ultimoEventoStream = millis();

  Serial.println("\nMudança detectada!");

  String path = data.dataPath();

  bool valor = data.boolData();

  Serial.print("Path: ");
  Serial.println(path);

  Serial.print("Valor: ");
  Serial.println(valor);

  for (int i = 0; i < 8; i++) {

    String caminho = "/" + String(NOMES[i]);

    if (path == caminho) {

      estados[i] = valor;

      digitalWrite(PINOS[i], valor ? LOW : HIGH);

      Serial.print("Atualizado -> ");
      Serial.print(NOMES[i]);
      Serial.print(": ");
      Serial.println(valor ? "ON" : "OFF");

      break;
    }
  }
}
// =========================
// TEMPO ESGOTADO
// =========================
void streamTimeoutCallback(bool timeout) {
  

  if (timeout) {


    Stream_timeout ++;

    if (Stream_timeout >= 5) {

     Stream_timeout = 0;
     reiniciar = true;
    }

    
    Serial.println("Stream timeout");

    if (!stream.httpConnected()) {
      Serial.println("Stream desconectado...");
    }
  }
}

// =========================
// Reiniciar Stream
// =========================
void reiniciarStream() {
  
  tentativasReconexao++;
  
  Serial.println("Reiniciando Stream...");

  Firebase.RTDB.endStream(&stream);

  delay(1500);

  if (Firebase.RTDB.beginStream(&stream, "/casa")) {

    Firebase.RTDB.setStreamCallback(
      &stream,
      streamCallback,
      streamTimeoutCallback
    );

    ultimoEventoStream = millis();

    reconexoesSucesso++;
    Stream_timeout = 0;

    Serial.println("Stream reconectado!");

  } else {

    Serial.print("Erro ao reconectar: ");
    Serial.println(stream.errorReason());

  }
}

// =========================
// LER FIREBASE
// =========================
void lerFirebase() {

  if (Firebase.RTDB.getJSON(&fbdo, "/casa")) {

    FirebaseJson &json = fbdo.jsonObject();

    FirebaseJsonData result;

    for (int i = 0; i < 8; i++) {

      json.get(result, NOMES[i]);

      if (result.success) {

        estados[i] = result.boolValue;

        Serial.print(NOMES[i]);
        Serial.print(": ");
        Serial.println(estados[i] ? "ON" : "OFF");
      }
    }

    aplicarEstados();

  } else {

    Serial.print("Erro Firebase: ");
    Serial.println(fbdo.errorReason());
  }
}

// =========================
// ENVIAR STATUS DOS BOTOES PARA FIREBASE
// =========================
void enviarFirebase(int index) {
  String path = "/casa/" + String(NOMES[index]);
  Firebase.RTDB.setBool(&fbdo, path, estados[index]);
}

// =========================
// ENVIAR STATUS DA SAUDE PARA FIREBASE
// =========================
void enviarStatus() {

  unsigned long inicio = millis();

  statusJson.clear();

  statusJson.set("wifi", (int)WiFi.status());
  statusJson.set("RSSI", (int)WiFi.RSSI());
  statusJson.set("IP", WiFi.localIP().toString());
  statusJson.set("tempo_envio", millis() - inicio);
  statusJson.set("heap", ESP.getFreeHeap());
  statusJson.set("maior_bloco", ESP.getMaxAllocHeap());
  statusJson.set("stream", stream.httpConnected());
  statusJson.set("timeouts", Stream_timeout);
  statusJson.set("reconexoes_sucesso_stream", reconexoesSucesso);
  statusJson.set("tentativas_reconexao_stream", tentativasReconexao);
  statusJson.set("firebase", Firebase.ready());
  statusJson.set("uptime", millis()/1000);
  statusJson.set("timestamp", (long)time(nullptr));

  if (!Firebase.RTDB.setJSON(&fbdo, "/status", &statusJson)) {

    Serial.println("Falha ao enviar status.");

  }
  
}

// ========================
// SETUP
// ========================
void setup() {
  Serial.begin(115200);

  for (int pino : PINOS) {
    pinMode(pino, OUTPUT);
  }

  pinMode(BOTAO_BOOT, INPUT_PULLUP);

  conectarWiFi();

  configurarHora();

  iniciarFirebase();

  lerFirebase();

  if (Firebase.RTDB.beginStream(&stream, "/casa")) {

    Serial.println("Stream iniciado!");

    ultimoEventoStream = millis();

    Firebase.RTDB.setStreamCallback(
      &stream,
      streamCallback,
      streamTimeoutCallback
    );

  } else {

    Serial.println("Erro ao iniciar stream");
    Serial.println(stream.errorReason());
  }
}

// ========================
// LOOP
// ========================
void loop() {
  
  // RECEBE A SOLICITAÇÃO PARA REINICIAR
  if (reiniciar) {
    reiniciar = false;
    reiniciarStream();
}

  if (!Firebase.ready()) {

    Serial.println("Firebase morreu. Reiniciando ESP...");

    delay(1000);

    ESP.restart();
  }

  static unsigned long lastDebug = 0;

  if (millis() - lastDebug > 10000) {

    lastDebug = millis();


    unsigned long inicio = millis();
    enviarStatus();

    Serial.println("\n------ STATUS ------");

    unsigned long s = millis() / 1000;

    Serial.printf("Uptime: %luh %lum %lus\n",
                  s / 3600,
                  (s % 3600) / 60,
                  s % 60);

    // ===== REDE =====
    Serial.print("WiFi: ");
    Serial.println(WiFi.status());

    Serial.print("RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");

    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

    // ===== FIREBASE =====
    Serial.print("Firebase: ");
    Serial.println(Firebase.ready());

    Serial.print("Tempo envio: ");
    Serial.print(millis() - inicio);
    Serial.println(" ms");

    // ===== MEMÓRIA =====
    int heapAtual = ESP.getFreeHeap();

    if (heapAtual < menorHeap) {
      menorHeap = heapAtual;
    }

    Serial.print("Heap Livre: ");
    Serial.println(heapAtual);

    Serial.print("Menor Heap: ");
    Serial.println(menorHeap);

    Serial.print("Maior Bloco: ");
    Serial.println(ESP.getMaxAllocHeap());

    // ===== STREAM =====
    Serial.print("Stream: ");
    Serial.println(stream.httpConnected());

    Serial.print("Timeouts: ");
    Serial.println(Stream_timeout);

    Serial.print("Reconexões Stream -> Tentativas: "); 
    Serial.print(tentativasReconexao); 
    Serial.print(" | Sucessos: "); 
    Serial.println(reconexoesSucesso);

    Serial.println("--------------------");
  }

  // Stream caiu
  if (Firebase.ready() && !stream.httpConnected()) {
    reiniciar = true;
  }
  
  if (digitalRead(BOTAO_BOOT) == LOW) {
    ESP.restart();
  }
  /*
    Muita gente subestima os degraus 
    porque está olhando só para o topo da escada.
  }*/
}