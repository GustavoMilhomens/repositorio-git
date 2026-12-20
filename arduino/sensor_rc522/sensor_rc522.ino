#include <SPI.h>                         // Comunicação SPI do RC522.
#include <MFRC522.h>                     // Funções do leitor RFID.
#include <LiquidCrystal.h>               // Controle do LCD.
#include <string.h>                      // Funções para copiar e limpar dados.

LiquidCrystal lcd(7, 6, 5, 4, 3, 2);    // LCD: RS, E, D4, D5, D6, D7.
MFRC522 rfid(10, 9);                     // RC522: SDA/SS em D10 e RST em D9.
MFRC522::MIFARE_Key keyA;                // Chave usada para MIFARE Classic.

const byte BUTTON_PIN = A1;              // Botão entre A1 e GND.
const byte BUZZER_PIN = 8;               // Buzzer no pino D8.
const byte DATA_BLOCK = 4;               // Primeiro bloco/página de dados.
const byte DATA_SIZE = 16;               // Tamanho do registro armazenado.
const byte MAX_TEXT_SIZE = 13;           // Espaço para marcador, tamanho e até 13 bytes de texto.
const unsigned long DEBOUNCE_MS = 40;    // Tempo de debounce do botão.

enum Mode { READ_MODE, WRITE_MODE, CLEAR_MODE }; // Modos disponíveis.
Mode mode = READ_MODE;                   // Inicia no modo de leitura.

char valueToWrite[MAX_TEXT_SIZE + 1] = ""; // Texto preparado para gravação.
bool valueReady = false;                 // Indica se há texto preparado.
bool lastButtonReading = HIGH;           // Última leitura bruta do botão.
bool stableButtonState = HIGH;           // Estado estável do botão.
unsigned long lastDebounceTime = 0;      // Instante da última mudança do botão.

void showMessage(const char *line1, const char *line2) { // Mostra duas linhas no LCD.
  lcd.clear();                            // Limpa o LCD.
  lcd.setCursor(0, 0);                    // Posiciona na primeira linha.
  lcd.print(line1);                       // Mostra a primeira mensagem.
  lcd.setCursor(0, 1);                    // Posiciona na segunda linha.
  lcd.print(line2);                       // Mostra a segunda mensagem.
}                                         // Fim da função de mensagem.

void beepRead() {                         // Som de leitura concluída.
  tone(BUZZER_PIN, 1000, 90);             // Primeiro bip.
  delay(120);                             // Aguarda o primeiro bip.
  tone(BUZZER_PIN, 1400, 120);            // Segundo bip, mais agudo.
  delay(150);                             // Aguarda o segundo bip.
  noTone(BUZZER_PIN);                     // Para o buzzer.
}                                         // Fim do som de leitura.

void beepWrite() {                        // Som de gravação concluída.
  tone(BUZZER_PIN, 700, 100);             // Primeiro bip.
  delay(130);                             // Aguarda.
  tone(BUZZER_PIN, 1000, 100);            // Segundo bip.
  delay(130);                             // Aguarda.
  tone(BUZZER_PIN, 1500, 180);            // Terceiro bip, mais agudo.
  delay(200);                             // Aguarda.
  noTone(BUZZER_PIN);                     // Para o buzzer.
}                                         // Fim do som de gravação.

void beepClear() {                        // Som de cartão limpo.
  tone(BUZZER_PIN, 1500, 250);            // Bip longo e agudo.
  delay(280);                             // Aguarda.
  noTone(BUZZER_PIN);                     // Para o buzzer.
}                                         // Fim do som de limpeza.

void beepError() {                        // Som de erro.
  for (byte i = 0; i < 3; i++) {          // Repete três vezes.
    tone(BUZZER_PIN, 350, 180);           // Bip grave.
    delay(240);                           // Intervalo entre bipes.
  }                                       // Fim da repetição.
  noTone(BUZZER_PIN);                     // Para o buzzer.
}                                         // Fim do som de erro.

void beepMode() {                         // Som ao trocar de modo.
  int frequency = (mode == READ_MODE) ? 800 : (mode == WRITE_MODE) ? 1200 : 1600; // Tom por modo.
  tone(BUZZER_PIN, frequency, 100);       // Toca o tom selecionado.
  delay(120);                             // Aguarda o tom.
  noTone(BUZZER_PIN);                     // Para o buzzer.
}                                         // Fim do som de troca de modo.

void showMode() {                         // Mostra o modo atual.
  if (mode == READ_MODE) {                // Verifica o modo de leitura.
    showMessage("Modo LEITURA", "Aproxime cartao"); // Mostra instrução de leitura.
  } else if (mode == WRITE_MODE) {        // Verifica o modo de escrita.
    showMessage("Modo ESCRITA", "Envie texto Serial"); // Mostra instrução de escrita.
  } else {                                // Caso contrário, está no modo de limpeza.
    showMessage("Modo LIMPAR", "Aproxime cartao"); // Mostra instrução de limpeza.
  }                                       // Fim da seleção de mensagem.
}                                         // Fim da função de modo.

void printLcdUtf8(const byte *text, byte length) { // Mostra texto no LCD convertendo acentos comuns.
  for (byte i = 0; i < length && text[i] != 0; i++) { // Percorre os bytes do texto.
    byte ch = text[i];                    // Guarda o byte atual.
    if (ch == 0xC3 && i + 1 < length) {   // Verifica se começa um acento UTF-8 comum.
      byte accent = text[++i];            // Lê o byte que identifica a letra acentuada.
      char plain = '?';                   // Caractere padrão para acento não mapeado.
      switch (accent) {                   // Converte a letra para uma versão sem acento.
        case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: plain = 'A'; break; // ÀÁÂÃÄ.
        case 0x87: plain = 'C'; break;    // Ç.
        case 0x88: case 0x89: case 0x8A: case 0x8B: plain = 'E'; break; // ÈÉÊË.
        case 0x8C: case 0x8D: case 0x8E: case 0x8F: plain = 'I'; break; // ÌÍÎÏ.
        case 0x91: plain = 'N'; break;    // Ñ.
        case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: plain = 'O'; break; // ÒÓÔÕÖ.
        case 0x99: case 0x9A: case 0x9B: case 0x9C: plain = 'U'; break; // ÙÚÛÜ.
        case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: plain = 'a'; break; // àáâãä.
        case 0xA7: plain = 'c'; break;    // ç.
        case 0xA8: case 0xA9: case 0xAA: case 0xAB: plain = 'e'; break; // èéêë.
        case 0xAC: case 0xAD: case 0xAE: case 0xAF: plain = 'i'; break; // ìíîï.
        case 0xB1: plain = 'n'; break;    // ñ.
        case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: plain = 'o'; break; // òóôõö.
        case 0xB9: case 0xBA: case 0xBB: case 0xBC: plain = 'u'; break; // ùúûü.
      }                                     // Fim da conversão.
      lcd.write(plain);                   // Mostra a letra convertida.
    } else if (ch < 0x80) {               // Verifica se é um caractere ASCII.
      lcd.write(ch);                      // Mostra o caractere ASCII.
    } else {                              // Trata bytes desconhecidos.
      lcd.write('?');                     // Mostra interrogação em vez de caractere corrompido.
    }                                     // Fim do tratamento do byte.
  }                                       // Fim do percurso do texto.
}                                         // Fim da função de texto do LCD.

bool readClassic(byte *data) {            // Lê o bloco de dados de um MIFARE Classic.
  MFRC522::StatusCode status;             // Guarda o resultado da operação.
  status = rfid.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, DATA_BLOCK, &keyA, &(rfid.uid)); // Autentica o bloco.
  if (status != MFRC522::STATUS_OK) {     // Verifica falha de autenticação.
    Serial.print("Falha de autenticacao: "); // Informa a falha.
    Serial.println(rfid.GetStatusCodeName(status)); // Mostra o motivo.
    return false;                         // Retorna falha.
  }                                       // Fim do teste de autenticação.
  byte buffer[18];                        // Buffer exigido pela biblioteca.
  byte size = sizeof(buffer);             // Informa o tamanho do buffer.
  status = rfid.MIFARE_Read(DATA_BLOCK, buffer, &size); // Lê o bloco.
  rfid.PCD_StopCrypto1();                 // Encerra a autenticação.
  if (status != MFRC522::STATUS_OK) {     // Verifica falha de leitura.
    Serial.print("Falha de leitura: ");   // Informa a falha.
    Serial.println(rfid.GetStatusCodeName(status)); // Mostra o motivo.
    return false;                         // Retorna falha.
  }                                       // Fim do teste de leitura.
  memcpy(data, buffer, DATA_SIZE);        // Copia os 16 bytes lidos.
  return true;                            // Retorna sucesso.
}                                         // Fim da leitura Classic.

bool writeClassic(const byte *data) {     // Grava os 16 bytes no bloco Classic.
  MFRC522::StatusCode status;             // Guarda o resultado da operação.
  status = rfid.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, DATA_BLOCK, &keyA, &(rfid.uid)); // Autentica o bloco.
  if (status != MFRC522::STATUS_OK) {     // Verifica falha de autenticação.
    Serial.print("Falha de autenticacao: "); // Informa a falha.
    Serial.println(rfid.GetStatusCodeName(status)); // Mostra o motivo.
    return false;                         // Retorna falha.
  }                                       // Fim do teste de autenticação.
  status = rfid.MIFARE_Write(DATA_BLOCK, (byte *)data, DATA_SIZE); // Grava os dados no bloco.
  rfid.PCD_StopCrypto1();                 // Encerra a autenticação.
  if (status != MFRC522::STATUS_OK) {     // Verifica falha de gravação.
    Serial.print("Falha de gravacao: ");  // Informa a falha.
    Serial.println(rfid.GetStatusCodeName(status)); // Mostra o motivo.
    return false;                         // Retorna falha.
  }                                       // Fim do teste de gravação.
  return true;                            // Retorna sucesso.
}                                         // Fim da gravação Classic.

bool readUltralight(byte *data) {         // Lê 16 bytes de um Ultralight/NTAG.
  byte buffer[18];                        // Buffer exigido pela biblioteca.
  byte size = sizeof(buffer);             // Informa o tamanho do buffer.
  MFRC522::StatusCode status = rfid.MIFARE_Read(DATA_BLOCK, buffer, &size); // Lê quatro páginas.
  if (status != MFRC522::STATUS_OK) {     // Verifica falha de leitura.
    Serial.print("Falha de leitura: ");   // Informa a falha.
    Serial.println(rfid.GetStatusCodeName(status)); // Mostra o motivo.
    return false;                         // Retorna falha.
  }                                       // Fim do teste de leitura.
  memcpy(data, buffer, DATA_SIZE);        // Copia os 16 bytes lidos.
  return true;                            // Retorna sucesso.
}                                         // Fim da leitura Ultralight.

bool writeUltralight(const byte *data) {  // Grava quatro páginas em um Ultralight/NTAG.
  for (byte i = 0; i < 4; i++) {          // Percorre as quatro páginas de dados.
    MFRC522::StatusCode status = rfid.MIFARE_Ultralight_Write(DATA_BLOCK + i, (byte *)&data[i * 4], 4); // Grava uma página.
    if (status != MFRC522::STATUS_OK) {   // Verifica falha de gravação.
      Serial.print("Falha na pagina ");   // Informa a página com falha.
      Serial.print(DATA_BLOCK + i);       // Mostra o número da página.
      Serial.print(": ");                 // Separa o número do erro.
      Serial.println(rfid.GetStatusCodeName(status)); // Mostra o motivo.
      return false;                       // Retorna falha.
    }                                     // Fim do teste da página.
  }                                       // Fim do percurso das páginas.
  return true;                            // Retorna sucesso.
}                                         // Fim da gravação Ultralight.

bool readCardData(byte *data) {           // Lê os dados conforme o tipo do cartão.
  MFRC522::PICC_Type type = rfid.PICC_GetType(rfid.uid.sak); // Identifica o cartão.
  if (type == MFRC522::PICC_TYPE_MIFARE_1K || type == MFRC522::PICC_TYPE_MIFARE_4K) { // Verifica MIFARE Classic.
    return readClassic(data);             // Lê o bloco Classic.
  }                                       // Fim do teste Classic.
  if (type == MFRC522::PICC_TYPE_MIFARE_UL) { // Verifica Ultralight/NTAG.
    return readUltralight(data);          // Lê as páginas Ultralight.
  }                                       // Fim do teste Ultralight.
  Serial.println("Tipo de cartao nao suportado."); // Informa tipo não suportado.
  return false;                           // Retorna falha.
}                                         // Fim da leitura por tipo.

bool writeCardData(const byte *data) {    // Grava os dados conforme o tipo do cartão.
  MFRC522::PICC_Type type = rfid.PICC_GetType(rfid.uid.sak); // Identifica o cartão.
  if (type == MFRC522::PICC_TYPE_MIFARE_1K || type == MFRC522::PICC_TYPE_MIFARE_4K) { // Verifica MIFARE Classic.
    return writeClassic(data);            // Grava o bloco Classic.
  }                                       // Fim do teste Classic.
  if (type == MFRC522::PICC_TYPE_MIFARE_UL) { // Verifica Ultralight/NTAG.
    return writeUltralight(data);         // Grava as páginas Ultralight.
  }                                       // Fim do teste Ultralight.
  Serial.println("Tipo de cartao nao suportado."); // Informa tipo não suportado.
  return false;                           // Retorna falha.
}                                         // Fim da gravação por tipo.

void printCardText(const byte *data, byte length) {
  Serial.print("Conteudo lido: ");
  if (length == 0) {
    Serial.println("(cartao vazio)");
    showMessage("Cartao vazio", "Sem valor gravado");
    return;
  }

  Serial.write((const uint8_t *)data + 3, length);
  Serial.println();

  lcd.clear();  // Apaga a mensagem anterior antes de mostrar o conteúdo.
  lcd.setCursor(0, 0);
  lcd.print("Valor do cartao");
  lcd.setCursor(0, 1);
  printLcdUtf8(data + 3, length);
}                           // Fim da exibição do texto.

void updateButton() {                     // Lê o botão com debounce e alterna os modos.
  bool reading = digitalRead(BUTTON_PIN);  // Lê o estado atual do botão.
  if (reading != lastButtonReading) {      // Verifica se a leitura mudou.
    lastDebounceTime = millis();           // Reinicia o temporizador.
  }                                       // Fim do teste de mudança.
  if (millis() - lastDebounceTime >= DEBOUNCE_MS) { // Aguarda o tempo de debounce.
    if (reading != stableButtonState) {   // Verifica mudança estável.
      stableButtonState = reading;        // Guarda o novo estado.
      if (stableButtonState == LOW) {     // Detecta pressionamento com INPUT_PULLUP.
        mode = (Mode)((mode + 1) % 3);    // Alterna leitura, escrita e limpeza.
        valueReady = false;               // Exige novo texto ao entrar no modo de escrita.
        beepMode();                       // Toca o som correspondente ao modo.
        showMode();                       // Exibe o modo atual.
        if (mode == WRITE_MODE) {         // Verifica se entrou em escrita.
          Serial.println("Modo ESCRITA: envie de 1 a 13 bytes pelo Monitor Serial."); // Pede texto.
        } else if (mode == CLEAR_MODE) {  // Verifica se entrou em limpeza.
          Serial.println("Modo LIMPAR: aproxime o cartao para apagar o registro."); // Pede cartão.
        } else {                          // Caso contrário, está em leitura.
          Serial.println("Modo LEITURA: aproxime o cartao."); // Pede cartão.
        }                                 // Fim da seleção de instrução.
      }                                   // Fim do teste de pressionamento.
    }                                     // Fim do teste de estado estável.
  }                                       // Fim do teste de debounce.
  lastButtonReading = reading;            // Guarda a leitura para a próxima verificação.
}                                         // Fim da função do botão.

void setup() {                            // Inicializa o sistema.
  pinMode(BUTTON_PIN, INPUT_PULLUP);      // Ativa pull-up; botão ligado entre A1 e GND.
  pinMode(BUZZER_PIN, OUTPUT);            // Configura o buzzer como saída.
  Serial.begin(9600);                     // Inicia o Monitor Serial.
  Serial.setTimeout(1000);                // Define timeout para receber texto serial.
  lcd.begin(16, 2);                       // Inicializa o LCD 16x2.
  SPI.begin();                            // Inicializa SPI.
  rfid.PCD_Init();                        // Inicializa o RC522.
  delay(4);                               // Aguarda a estabilização do leitor.
  for (byte i = 0; i < 6; i++) {          // Percorre os bytes da chave MIFARE.
    keyA.keyByte[i] = 0xFF;               // Define a chave padrão.
  }                                       // Fim da configuração da chave.
  Serial.println("Iniciado em modo LEITURA."); // Informa o modo inicial.
  Serial.println("Botao A1 alterna: ler, escrever, limpar."); // Explica os modos.
  showMode();                             // Mostra o modo inicial.
}                                         // Fim da inicialização.

void loop() {                             // Executa repetidamente.
  updateButton();                         // Atualiza o modo pelo botão.

  if (mode == WRITE_MODE && Serial.available()) { // Recebe texto somente no modo de escrita.
    String input = Serial.readStringUntil('\n'); // Lê até Enter.
    input.trim();                         // Remove espaços e retornos nas extremidades.
    if (input.length() == 0 || input.length() > MAX_TEXT_SIZE) { // Valida o tamanho em bytes.
      valueReady = false;                 // Cancela valor inválido.
      Serial.println("Valor invalido: use de 1 a 13 bytes."); // Informa limite.
      showMessage("Valor invalido", "Maximo 13 bytes"); // Mostra erro no LCD.
      beepError();                        // Toca o som de erro.
      return;                             // Aguarda novo valor.
    }                                     // Fim da validação.
    input.toCharArray(valueToWrite, sizeof(valueToWrite)); // Copia o texto para o buffer.
    valueReady = true;                    // Marca o valor como pronto.
    Serial.print("Valor pronto: ");       // Identifica o valor preparado.
    Serial.println(valueToWrite);         // Mostra o valor recebido.
    showMessage("Valor preparado", "Aproxime cartao"); // Instrui aproximar o cartão.
  }                                       // Fim da recepção serial.

  if (!rfid.PICC_IsNewCardPresent()) return; // Aguarda novo cartão.
  if (!rfid.PICC_ReadCardSerial()) return; // Lê o cartão.

  byte data[DATA_SIZE];                   // Reserva o registro de 16 bytes.
  bool operationOk = false;               // Inicializa o resultado como falha.

  if (mode == READ_MODE) {                // Executa leitura no modo de leitura.
    operationOk = readCardData(data);     // Lê os dados do cartão.
    if (operationOk) {                    // Verifica se a leitura deu certo.
      bool validRecord = data[0] == 'R' && data[1] == 'F' && data[2] <= MAX_TEXT_SIZE; // Confere marcador e tamanho.
      if (!validRecord) {                 // Trata cartão sem registro criado por este código.
        Serial.println("Cartao vazio ou sem registro reconhecido."); // Informa que não há valor reconhecido.
        showMessage("Cartao vazio", "Sem valor gravado"); // Mostra mensagem de vazio no LCD.
      } else {                            // Trata registro válido.
        printCardText(data, data[2]);     // Exibe somente os bytes indicados pelo tamanho.
      }                                   // Fim do tratamento do registro.
      beepRead();                         // Toca o som de leitura.
    } else {                              // Trata falha na leitura.
      showMessage("Falha na leitura", "Veja Monitor Serial"); // Mostra erro.
      beepError();                        // Toca o som de erro.
    }                                     // Fim do resultado de leitura.
  } else if (mode == WRITE_MODE) {        // Executa gravação no modo de escrita.
    if (!valueReady) {                    // Verifica se foi enviado um texto.
      Serial.println("Envie primeiro o texto pelo Monitor Serial."); // Pede o texto.
      showMessage("Envie o texto", "pelo Monitor Serial"); // Mostra instrução.
      beepError();                        // Toca o som de erro.
    } else {                              // Grava quando há texto preparado.
      memset(data, 0, sizeof(data));      // Limpa o registro antes de preencher.
      data[0] = 'R';                      // Grava o primeiro byte marcador.
      data[1] = 'F';                      // Grava o segundo byte marcador.
      data[2] = strlen(valueToWrite);     // Grava o tamanho exato do texto.
      memcpy(data + 3, valueToWrite, data[2]); // Copia somente os bytes do texto.
      operationOk = writeCardData(data);  // Grava o registro no cartão.
      if (operationOk) {                  // Verifica se gravou com sucesso.
        Serial.println("Gravacao concluida."); // Confirma a gravação.
        showMessage("Gravacao concluida", "Dados gravados"); // Confirma no LCD.
        valueReady = false;               // Exige novo texto para outra gravação.
        beepWrite();                      // Toca o som de gravação.
      } else {                            // Trata falha de gravação.
        Serial.println("Falha na gravacao."); // Informa a falha.
        showMessage("Falha ao gravar", "Veja Monitor Serial"); // Mostra erro.
        beepError();                      // Toca o som de erro.
      }                                   // Fim do resultado de gravação.
    }                                     // Fim do teste de valor preparado.
  } else {                                // Executa limpeza no modo CLEAR_MODE.
    memset(data, 0, sizeof(data));        // Prepara 16 bytes zerados.
    operationOk = writeCardData(data);    // Apaga o registro armazenado no bloco/páginas.
    if (operationOk) {                    // Verifica se a limpeza deu certo.
      Serial.println("Registro apagado. Cartao vazio."); // Confirma que o registro foi apagado.
      showMessage("Cartao limpo", "Sem valor gravado"); // Confirma no LCD.
      beepClear();                        // Toca o som de limpeza.
    } else {                              // Trata falha de limpeza.
      Serial.println("Falha ao limpar o cartao."); // Informa a falha.
      showMessage("Falha ao limpar", "Veja Monitor Serial"); // Mostra erro.
      beepError();                        // Toca o som de erro.
    }                                     // Fim do resultado da limpeza.
  }                                       // Fim da seleção de modo.

  rfid.PICC_HaltA();                      // Encerra a comunicação com o cartão.
  rfid.PCD_StopCrypto1();                 // Encerra a criptografia MIFARE.
  delay(500);                             // Aguarda antes de aceitar outra leitura.
  showMode();                             // Volta a mostrar o modo atual.
}                      