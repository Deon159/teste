#include <WiFi.h>
#include <ESP32Servo.h>

#define PIN_SALA 19
#define PIN_QUARTO1 18
#define PIN_QUARTO2 17
#define PIN_QUARTO3 16
#define PIN_QUARTO4 14
#define PIN_COZINHA 27
#define PIN_FUNDO 33
#define PIN_VARANDA 32
#define PIN_VENTILADOR 15
#define BOOT 0

const int PINOS[] = {PIN_SALA, PIN_QUARTO1, PIN_QUARTO2, PIN_QUARTO3, PIN_QUARTO4, PIN_COZINHA, PIN_FUNDO, PIN_VARANDA, PIN_VENTILADOR};
const char* NOMES[] = {"Sala", "Quarto1", "Quarto2", "Quarto3", "Quarto4", "Cozinha", "Fundo", "Varanda", "Ventilador"};
bool estados[9] = {true, false, false, false, false, false, false, false, false};
bool tudo = false;

const char* ssid = "AcessoNegado_NobreFibra_2G";
const char* password = "08288603";
IPAddress local_IP(192, 168, 100, 177);
IPAddress gateway(192, 168, 100, 1);
IPAddress subnet(255, 255, 255, 0);

WiFiServer server(8070);

void setup() {
  Serial.begin(115200);
  for (int pino : PINOS) pinMode(pino, OUTPUT);
  pinMode(BOOT, INPUT_PULLUP);

  if (!WiFi.config(local_IP, gateway, subnet)) {
    Serial.println("STA Failed to configure");
  }

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi conectado! IP: " + WiFi.localIP().toString());
  server.begin();
}

void verificarWiFi() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi desconectado, reconectando...");
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.print(".");
    }
    Serial.println("\nWiFi reconectado!");
  }
}

String getPath(String request) {
  int start = request.indexOf("GET /") + 5;
  int end = request.indexOf(" ", start);
  return request.substring(start, end);
}

void processarRequisicao(String& request) {
  String path = getPath(request);
  for (int i = 0; i < 9; i++) {
    if (path == String((char)('A' + i))) {
      estados[i] = !estados[i];
      digitalWrite(PINOS[i], estados[i] ? HIGH : LOW);
      return;
    }
  }
  if (path == "tudo") {
    tudo = !tudo;
    for (int i = 0; i < 9; i++) {
      estados[i] = tudo;
      digitalWrite(PINOS[i], tudo ? HIGH : LOW);
    }
  }
}

void enviarHTML(WiFiClient& client) {
  client.println(F("HTTP/1.1 200 OK"));
  client.println(F("Content-type:text/html"));
  client.println(F("Connection: close"));
  client.println();

  client.print(F(R"rawliteral(
<!DOCTYPE html>
<html lang="pt-br">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Smart Room</title>
<link href="https://cdn.jsdelivr.net/npm/bootstrap@5.3.1/dist/css/bootstrap.min.css" rel="stylesheet">
<style>
.fundo { background-color: rgb(114, 112, 124); }
.rotating-element { )rawliteral"));
  client.print(estados[8] ? F("animation: rotate 0.6s infinite linear;") : F("animation: rotate 0s ease;"));
  client.print(F(R"rawliteral(
}
@keyframes rotate { from { transform: rotate(0deg); } to { transform: rotate(360deg); } }
</style>
</head>
<body class="fundo">
<!-- Alerta de boas-vindas -->
<div class="position-fixed top-0 start-50 translate-middle-x p-3" style="z-index: 11">
  <div id="welcomeToast" class="toast" role="alert" aria-live="assertive" aria-atomic="true" data-bs-autohide="true" data-bs-delay="3000">
    <div class="toast-header">
      <strong class="me-auto">Bem-vindo!</strong>
      <button type="button" class="btn-close" data-bs-dismiss="toast" aria-label="Close"></button>
    </div>
    <div class="toast-body">
      Controle a casa com um toque!
    </div>
  </div>
</div>
<nav class="navbar navbar-expand-lg navbar-dark bg-dark">
<div class="container-fluid">
<a class="navbar-brand" href="#">
<img src="https://cdn-icons-png.flaticon.com/128/10307/10307932.png" width="30" height="30"> Smart Room
</a>
</div>
</nav>
<br><br>
<center>
<a data-bs-toggle="collapse" href="#collapseExample" role="button" aria-expanded="false" aria-controls="collapseExample">
<img src="https://cdn-icons-png.flaticon.com/128/2668/2668384.png" width="200"><br><br>
<img src="https://cdn-icons-png.flaticon.com/128/8066/8066255.png" width="40">
</a>
<div class="collapse show" id="collapseExample"><br><br>
<div class="d-flex justify-content-evenly">
<div class="btn-group" role="group">
)rawliteral"));

  for (int i = 0; i < 9; i++) {
    if (i % 3 == 0 && i > 0) client.print(F("</div></div><br><div class='btn-group' role='group'>"));
    client.print(F("<a href='"));
    client.print((char)('A' + i));
    client.print(F("' class='btn btn-outline-dark'>"));
    client.print(estados[i] ? F("<img src='https://cdn-icons-png.flaticon.com/512/566/566461.png' width='75'>") 
                            : F("<img src='https://cdn-icons-png.flaticon.com/128/566/566359.png' width='75'>"));
    client.print(F("<br>"));
    client.print(NOMES[i]);
    client.print(F("</a>"));
  }

  client.print(F(R"rawliteral(
</div></div>
<br><div class="d-grid gap-2 col-2 mx-auto">
<a href="tudo" class="btn btn-outline-dark" width="75">Tudo<br>)rawliteral"));
  client.print(tudo ? F("<img src='https://cdn-icons-png.flaticon.com/512/141/141978.png' width='30'><br>on") 
                    : F("<img src='https://cdn-icons-png.flaticon.com/512/121/121124.png' width='30'><br>off"));
  client.print(F(R"rawliteral(
</a></div><br><br></center>
<script src="https://cdn.jsdelivr.net/npm/bootstrap@5.3.1/dist/js/bootstrap.bundle.min.js"></script>
<script>
  document.addEventListener('DOMContentLoaded', function() {
    var toastEl = document.getElementById('welcomeToast');
    var toast = new bootstrap.Toast(toastEl);
    toast.show();
  });
</script>
</body>
</html>
)rawliteral"));
}

void loop() {
  verificarWiFi();
  WiFiClient client = server.available();
  if (!client) return;

  Serial.println("Novo Cliente");
  String request = "";
  unsigned long timeout = millis() + 5000;
  while (client.connected() && millis() < timeout) {
    if (client.available()) {
      char c = client.read();
      request += c;
      if (c == '\n' && request.endsWith("\r\n\r\n")) break;
    }
  }

  if (request.length() > 0) {
    Serial.println("Request recebido:\n" + request);
    processarRequisicao(request);
    enviarHTML(client);
  }

  client.flush();
  client.stop();
  Serial.println("Client Disconnected.");
}