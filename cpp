#include <WiFiNINA.h>

const char* ssid = "SinGarabatos mesa2";
const char* password = "PrometoNoDecirGarabatos";

const uint8_t pinesLed[] = {5, 6, 7, 8};
const uint8_t cantidadLeds = sizeof(pinesLed) / sizeof(pinesLed[0]);
bool estado[cantidadLeds] = {false, false, false, false};
unsigned long apagarEn = 0;

WiFiServer server(80);

void enviarRespuesta(WiFiClient& client, int codigo, const char* tipo, const String& cuerpo) {
  const char* estadoHttp = codigo == 200 ? "OK" :
                           codigo == 204 ? "No Content" :
                           codigo == 400 ? "Bad Request" :
                           codigo == 404 ? "Not Found" : "Method Not Allowed";
  client.print("HTTP/1.1 ");
  client.print(codigo);
  client.print(" ");
  client.println(estadoHttp);
  client.print("Content-Type: ");
  client.println(tipo);
  client.println("Access-Control-Allow-Origin: *");
  client.println("Access-Control-Allow-Methods: GET, OPTIONS");
  client.println("Access-Control-Allow-Headers: Content-Type");
  client.println("Connection: close");
  client.print("Content-Length: ");
  client.println(cuerpo.length());
  client.println();
  client.print(cuerpo);
}

void enviarEstado(WiFiClient& client) {
  String json = "{\"leds\":[";
  for (uint8_t i = 0; i < cantidadLeds; i++) {
    if (i > 0) json += ",";
    json += estado[i] ? "true" : "false";
  }
  json += "]}";
  enviarRespuesta(client, 200, "application/json", json);
}

void setLed(int id, bool encendido) {
  estado[id] = encendido;
  digitalWrite(pinesLed[id], encendido ? HIGH : LOW);

  if (!encendido && id == 0) {
    apagarEn = 0;
  }
}

String parametro(const String& destino, const char* nombre) {
  int inicioConsulta = destino.indexOf('?');
  if (inicioConsulta < 0) return "";

  String consulta = destino.substring(inicioConsulta + 1);
  String buscado = String(nombre) + "=";
  int inicio = consulta.indexOf(buscado);
  if (inicio < 0 || (inicio > 0 && consulta.charAt(inicio - 1) != '&')) return "";

  inicio += buscado.length();
  int fin = consulta.indexOf('&', inicio);
  if (fin < 0) fin = consulta.length();
  return consulta.substring(inicio, fin);
}

void atenderCliente(WiFiClient& client) {
  client.setTimeout(1000);
  String linea = client.readStringUntil('\n');
  linea.trim();

  String encabezado;
  do {
    encabezado = client.readStringUntil('\n');
    encabezado.trim();
  } while (client.connected() && encabezado.length() > 0);

  int primerEspacio = linea.indexOf(' ');
  int segundoEspacio = linea.indexOf(' ', primerEspacio + 1);
  if (primerEspacio < 0 || segundoEspacio < 0) {
    enviarRespuesta(client, 400, "text/plain", "solicitud invalida");
    return;
  }

  String metodo = linea.substring(0, primerEspacio);
  String destino = linea.substring(primerEspacio + 1, segundoEspacio);
  if (metodo == "OPTIONS") {
    enviarRespuesta(client, 204, "text/plain", "");
    return;
  }
  if (metodo != "GET") {
    enviarRespuesta(client, 405, "text/plain", "metodo no permitido");
    return;
  }

  int inicioConsulta = destino.indexOf('?');
  String ruta = inicioConsulta < 0 ? destino : destino.substring(0, inicioConsulta);

  if (ruta == "/status") {
    enviarEstado(client);
    return;
  }

  if (ruta == "/led") {
    String idTexto = parametro(destino, "id");
    String estadoTexto = parametro(destino, "state");
    int id = idTexto.toInt();
    if (idTexto.length() == 0 || String(id) != idTexto ||
        id < 0 || id >= cantidadLeds ||
        (estadoTexto != "0" && estadoTexto != "1")) {
      enviarRespuesta(client, 400, "text/plain", "id o estado invalido");
      return;
    }
    setLed(id, estadoTexto == "1");
    enviarEstado(client);
    return;
  }

  if (ruta == "/all") {
    String estadoTexto = parametro(destino, "state");
    if (estadoTexto != "" && estadoTexto != "0" && estadoTexto != "1") {
      enviarRespuesta(client, 400, "text/plain", "estado invalido");
      return;
    }
    bool encendido = estadoTexto != "0";
    for (uint8_t i = 0; i < cantidadLeds; i++) {
      setLed(i, encendido);
    }
    enviarEstado(client);
    return;
  }

  if (ruta == "/timer") {
    String SegundosTexto = parametro(destino, "Secs");
    long Secs = SegundosTexto.toInt();
    if (Secs < 5 || Secs > 120 || String(Secs) != SegundosTexto) {
      enviarRespuesta(client, 400, "text/plain", "Segundos fuera de rango");
      return;
    }
    if (estado[0]) {
      apagarEn = millis() + (unsigned long)Secs * 1000UL;
    }
    enviarEstado(client);
    return;
  }

  enviarRespuesta(client, 404, "text/plain", "ruta no encontrada");
}

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < cantidadLeds; i++) {
    pinMode(pinesLed[i], OUTPUT);
    digitalWrite(pinesLed[i], LOW);
  }

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println(WiFi.localIP());

  server.begin();
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    atenderCliente(client);
    client.stop();
  }

  if (apagarEn != 0 && (long)(millis() - apagarEn) >= 0) {
    setLed(0, false);
  }
}
