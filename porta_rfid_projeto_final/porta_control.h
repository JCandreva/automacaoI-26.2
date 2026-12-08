#pragma once

void registrarEvento(const String &nome, const String &acao);
void atualizarIndicadoresPorta();
void abrirPorta();
void fecharPorta();

bool lerReedSwitchFechado() {
  return !digitalRead(reedSwitch);
}

void atualizarEstadoReedSwitch() {
  if (!usarReedSwitch) {
    return;
  }

  bool leituraAtual = lerReedSwitchFechado();
  static bool leituraEstavel = leituraAtual;
  static bool candidato = leituraAtual;
  static unsigned long inicioDebounce = millis();

  if (leituraAtual != candidato) {
    candidato = leituraAtual;
    inicioDebounce = millis();
  }

  if (candidato == leituraEstavel) {
    atualizarIndicadoresPorta();
    return;
  }

  if (millis() - inicioDebounce < 50) {
    atualizarIndicadoresPorta();
    return;
  }

  leituraEstavel = candidato;
  portaFechadaPeloReed = leituraEstavel;
  Serial.print("Reed fisico: ");
  Serial.println(portaFechadaPeloReed ? "FECHADA" : "ABERTA");

  if (!portaFechadaPeloReed) {
    if (portaDestravada && !portaAbriuDesdeDestrave) {
      digitalWrite(saidareleporta, LOW);
      portaDestravada = false;
      portaAbriuDesdeDestrave = true;
      aguardandoFechamentoPorReed = true;
      portaEstaFechada = false;
      registrarEvento("REED", "ABRIU_FISICAMENTE");
      Serial.println("Estado virtual: ABERTA");
      atualizarIndicadoresPorta();
    }
  }
  else if (portaAbriuDesdeDestrave && portaEstaFechada == false) {
    digitalWrite(saidareleporta, LOW);
    portaDestravada = false;
    portaAbriuDesdeDestrave = false;
    aguardandoFechamentoPorReed = false;
    portaEstaFechada = true;
    registrarEvento("REED", "FECHOU_FISICAMENTE");
    Serial.println("Estado virtual: FECHADA");
    atualizarIndicadoresPorta();
  }
}

void atualizarIndicadoresPorta() {
  if (portaEstaFechada) {
    digitalWrite(amarelo, HIGH);
    digitalWrite(verde, LOW);
  }
  else {
    digitalWrite(amarelo, LOW);
    digitalWrite(verde, HIGH);
  }
}

void abrirPorta() {
  digitalWrite(saidareleporta, HIGH);
  portaDestravada = true;
  portaAbriuDesdeDestrave = false;
  aguardandoFechamentoPorReed = usarReedSwitch;
  inicioDestravamento = millis();
  inicioAberturaSemReed = millis();
  portaEstaFechada = false;
  atualizarIndicadoresPorta();
}

void fecharPorta() {
  digitalWrite(saidareleporta, LOW);
  portaDestravada = false;
  portaAbriuDesdeDestrave = false;
  aguardandoFechamentoPorReed = false;
  portaEstaFechada = true;
  atualizarIndicadoresPorta();
}

void atualizarFechamentoAutomatico() {
  // Sempre aplica timeout do destravamento para evitar estado travado quando
  // o Reed estiver desconectado, invertido ou com leitura instavel.
  if (portaDestravada && millis() - inicioDestravamento >= tempoMaximoDestravado) {
    fecharPorta();
    registrarEvento("AUTO_TIMEOUT", "FECHOU");
  }
}

void mudarEstadoPorta(const String &origem) {
  bool estavaFechada = portaEstaFechada;

  if (estavaFechada) {
    abrirPorta();
  }
  else {
    fecharPorta();
  }
  registrarEvento(origem, estavaFechada ? "ABRIU" : "FECHOU");
  tone(buzzer, 500, 500);
}

void processarBotaoFisico() {
  if (!digitalRead(botao)) {
    mudarEstadoPorta("BOTAO");
    while (!digitalRead(botao)) {
      delay(250);
    }
  }
}
