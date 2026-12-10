#include <WiFi.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Preferences.h>
#include <time.h>

static const int saidareleporta = 13;
static const int botao = 12;
static const int buzzer = 26;
static const int amarelo = 27;
static const int verde = 14;
static const int vermelho = 22;
static const int reedSwitch = 33;
static const int nfcSs = 5;
static const int nfcRst = 21;
static const int nfcSck = 18;
static const int nfcMiso = 19;
static const int nfcMosi = 23;

const char* wifiStaSsid = "";
const char* wifiStaPassword = "";
const long gmtOffsetSeconds = -3 * 3600;
const int daylightOffsetSeconds = 0;

WiFiServer server(80);
MFRC522 mfrc522(nfcSs, nfcRst);
Preferences preferences;

bool portaEstaFechada = true;
bool portaFechadaPeloReed = true;
bool portaDestravada = false;
bool portaAbriuDesdeDestrave = false;
bool aguardandoFechamentoPorReed = false;
const bool usarReedSwitch = true;
bool modoCadastroTag = false;
String nomeCadastroPendente = "";
bool horarioDefinido = false;
long long epochBaseSegundos = 0;
unsigned long millisBaseHorario = 0;
unsigned long inicioDestravamento = 0;
unsigned long inicioAberturaSemReed = 0;
const unsigned long tempoMaximoDestravado = 10000;
const unsigned long ttlAberturaSemReed = 2000;
const bool modoDiagnosticoNfc = true;
unsigned long nfcDiagLeiturasOk = 0;
unsigned long nfcDiagFalhasLeitura = 0;
unsigned long nfcDiagRecuperacoes = 0;
unsigned long nfcDiagTentativas = 0;
unsigned long nfcDiagUltimoPrint = 0;

static const int MAX_TAGS = 10;
static const int MAX_LOGS = 10;

struct TagAutorizada {
  String uid;
  String nome;
};

struct LogEvento {
  String dataHora;
  String nome;
  String acao;
};

TagAutorizada tagsAutorizadas[MAX_TAGS];
int quantidadeTagsAutorizadas = 0;
LogEvento logsEventos[MAX_LOGS];
int quantidadeLogs = 0;
bool alarmeAtivo = false;
unsigned long inicioAlarme = 0;
const unsigned long tempoMaximoAlarme = 60000;

#include "armazenamento.h"
#include "porta_control.h"
#include "pagina.h"

void setup() {
  Serial.begin(115200);
  Serial.print("Motivo do reset: ");
  Serial.println((int)esp_reset_reason());
  pinMode(saidareleporta, OUTPUT);
  pinMode(botao, INPUT_PULLUP);
  pinMode(amarelo, OUTPUT);
  pinMode(verde, OUTPUT);
  pinMode(vermelho, OUTPUT);
  pinMode(reedSwitch, INPUT_PULLUP);
  digitalWrite(amarelo, HIGH);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("Abre a porta, Mariquinha", "eunaoabro");
  if (strlen(wifiStaSsid) > 0) {
    WiFi.begin(wifiStaSsid, wifiStaPassword);
  }
  iniciarHorario();
  server.begin();

  // ESP32 padrao VSPI: SCK=18, MISO=19, MOSI=23, SS/SDA=5
  pinMode(nfcRst, OUTPUT);
  digitalWrite(nfcRst, LOW);
  delay(20);
  digitalWrite(nfcRst, HIGH);
  delay(50);

  SPI.end();
  SPI.begin(nfcSck, nfcMiso, nfcMosi, nfcSs);
  mfrc522.PCD_Init();
  mfrc522.PCD_AntennaOn();
  mfrc522.PCD_SetAntennaGain(MFRC522::RxGain_max);
  delay(100);

  byte versaoMFRC522 = mfrc522.PCD_ReadRegister(MFRC522::VersionReg);
  delay(20);
  byte segundaLeitura = mfrc522.PCD_ReadRegister(MFRC522::VersionReg);

  Serial.print("Versao MFRC522: 0x");
  Serial.print(versaoMFRC522, HEX);
  Serial.print(" / 0x");
  Serial.println(segundaLeitura, HEX);

  if (versaoMFRC522 == 0x00 || versaoMFRC522 == 0xFF ||
      segundaLeitura == 0x00 || segundaLeitura == 0xFF ||
      versaoMFRC522 != segundaLeitura) {
    Serial.println("ERRO NFC: SPI instavel. Verifique RST=21, SS/SDA=5, SCK=18, MISO=19, MOSI=23, GND comum e 3.3V do MFRC522.");
  }

  preferences.begin("rfiddoor", false);
  carregarTagsAutorizadas();
  carregarLogsEventos();
  atualizarEstadoReedSwitch();
  portaEstaFechada = true;
  atualizarIndicadoresPorta();
}

void loop() {
  atualizarEstadoReedSwitch();
  atualizarFechamentoAutomatico();
  processarBotaoFisico();
  wifiLoop();
  nfcLoop();
  nfcDiagnosticoLoop();
  atualizarAlarme();
  atualizarAvisoNegado();
  // Serial.println(lerReedSwitchFechado());
}
