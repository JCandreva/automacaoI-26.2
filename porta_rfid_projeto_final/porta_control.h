#pragma once

void registrarEvento(const String &nome, const String &acao);
void atualizarIndicadoresPorta();
void abrirPorta();
void fecharPorta();
void ativarAlarme();
void desativarAlarme(const String &quem);
bool lerReedSwitchFechado() {
  return !digitalRead(reedSwitch);
}
bool negadoAtivo = false;
bool negadoSomLigado = false;
unsigned long negadoInicio = 0;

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
    else if (!portaDestravada && portaEstaFechada) {
      // Porta abriu sem ter sido liberada: arrombamento
      portaAbriuDesdeDestrave = true;
      aguardandoFechamentoPorReed = true;
      portaEstaFechada = false;          // estado virtual passa a refletir a realidade
      registrarEvento("REED", "PORTA FORCADA");
      ativarAlarme();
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
   if (alarmeAtivo || negadoAtivo) {
    digitalWrite(amarelo, LOW);
    digitalWrite(verde, LOW);
    return;                       // o vermelho é controlado em atualizarAlarme()
  }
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
    if (alarmeAtivo) {
      desativarAlarme("BOTAO");
    }
    else {
      mudarEstadoPorta("BOTAO");
    }
    while (!digitalRead(botao)) {
      delay(250);
    }
  }
}

void ativarAlarme() {
  if (alarmeAtivo) return;
  alarmeAtivo = true;
  inicioAlarme = millis();
  digitalWrite(vermelho, HIGH);
  Serial.println("ALARME: porta forcada!");
}

void desativarAlarme(const String &quem) {
  if (!alarmeAtivo) return;
  alarmeAtivo = false;
  noTone(buzzer);
  digitalWrite(vermelho, LOW);
  registrarEvento(quem, "ALARME DESARMADO");
  atualizarIndicadoresPorta();
  Serial.println("Alarme desarmado.");
}

void atualizarAlarme() {
  if (!alarmeAtivo) return;

  if (millis() - inicioAlarme >= tempoMaximoAlarme) {
    desativarAlarme("AUTO_TIMEOUT");
    return;
  }

  static unsigned long ultimaTroca = 0;
  static bool somLigado = false;
  if (millis() - ultimaTroca >= 250) {
    ultimaTroca = millis();
    somLigado = !somLigado;
    digitalWrite(vermelho, somLigado);        // pisca em sincronia com a sirene
    if (somLigado) tone(buzzer, 2200);
    else noTone(buzzer);
  }
}


// ---- Aviso de tag negada (nao bloqueante) ----
const byte negadoPulsos = 3;
const unsigned long negadoPulsoMs = 150;     // tempo aceso/com som
const unsigned long negadoPeriodoMs = 300;   // pulso + pausa

void iniciarAvisoNegado() {
  if (alarmeAtivo) return;                   // o alarme tem prioridade
  negadoAtivo = true;
  negadoSomLigado = false;
  negadoInicio = millis();
  atualizarIndicadoresPorta();               // apaga o amarelo na hora
}

void atualizarAvisoNegado() {
  if (!negadoAtivo) return;

  if (alarmeAtivo) {                         // alarme comecou: ele assume LED e buzzer
    negadoAtivo = false;
    return;
  }

  unsigned long t = millis() - negadoInicio;

  if (t >= negadoPulsos * negadoPeriodoMs) {
    negadoAtivo = false;
    negadoSomLigado = false;
    digitalWrite(vermelho, LOW);
    noTone(buzzer);
    atualizarIndicadoresPorta();             // devolve o amarelo/verde
    return;
  }

  bool ligado = (t % negadoPeriodoMs) < negadoPulsoMs;
  digitalWrite(vermelho, ligado);

  if (ligado && !negadoSomLigado) tone(buzzer, 300);
  if (!ligado && negadoSomLigado) noTone(buzzer);
  negadoSomLigado = ligado;
}