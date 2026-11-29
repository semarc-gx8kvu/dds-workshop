const int CLOCK = 11;
const int FQ_UD = 10;
const int DATA = 9;
const int RST = 8;

// const unsigned long DDSClock = 125000000;
const unsigned long DDSClock = 124999354;

unsigned long targetFrequency = 10000000;
const uint8_t targetPhase = 0;

String serialBuffer = "";

void DDSReset() {
  digitalWrite(DATA, LOW);
  digitalWrite(FQ_UD, LOW);
  digitalWrite(CLOCK, LOW);

  pulseHigh(RST);
  pulseHigh(CLOCK);
  pulseHigh(FQ_UD);
}

void pulseHigh(int pin) {
  digitalWrite(pin, HIGH);
  delayMicroseconds(2);
  digitalWrite(pin, LOW);
}

unsigned long calculateDataWord(unsigned long freq) {
  // Use double for precision before casting back to 32-bit tuning word
  double tuningWord = ((double)freq * 4294967296.0) / (double)DDSClock;
  return (unsigned long)tuningWord;
}

void setFrequency(unsigned long freq, uint8_t phase) {
  unsigned long dataWord = calculateDataWord(freq);

  // Send 32-bit frequency tuning data word (LSB first)
  for (int i = 0; i < 32; i++) {
    digitalWrite(DATA, (dataWord & 0x01) ? HIGH : LOW);
    pulseHigh(CLOCK);
    dataWord >>= 1;
  }

  // Send 8-bit control/phase byte (LSB first)
  uint8_t lowerByte = (phase << 3) + 0; // No clock multiplier on AD9850; +1 for AD9851
  for (int i = 0; i < 8; i++) {
    digitalWrite(DATA, (lowerByte & 0x01) ? HIGH : LOW);
    pulseHigh(CLOCK);
    lowerByte >>= 1;
  }

  pulseHigh(FQ_UD);
}

void reportError(const String &message) {
  Serial.print("Error: ");
  Serial.println(message);
}

bool parseTargetFrequency(const String &rawJson, unsigned long &parsedFreq, String &errorMsg) {
  String s = rawJson;
  s.trim();

  if (s.length() == 0) {
    errorMsg = "Empty input";
    return false;
  }

  if (!s.startsWith("{") || !s.endsWith("}")) {
    errorMsg = "Invalid JSON object: expected '{' and '}'";
    return false;
  }

  // Locate "targetFrequency" key
  const char *key = "\"targetFrequency\"";
  int keyIndex = s.indexOf(key);
  if (keyIndex == -1) {
    errorMsg = "Missing \"targetFrequency\" key";
    return false;
  }

  // Locate colon after the key
  int colonIndex = s.indexOf(':', keyIndex + strlen(key));
  if (colonIndex == -1) {
    errorMsg = "Expected ':' after \"targetFrequency\"";
    return false;
  }

  // Extract substring after colon up to next ',' or '}'
  int endIndex = s.indexOf(',', colonIndex + 1);
  int braceIndex = s.indexOf('}', colonIndex + 1);
  if (endIndex == -1 || (braceIndex != -1 && braceIndex < endIndex)) {
    endIndex = braceIndex;
  }

  if (endIndex == -1) {
    errorMsg = "Malformed JSON value for \"targetFrequency\"";
    return false;
  }

  String valueStr = s.substring(colonIndex + 1, endIndex);
  valueStr.trim();

  if (valueStr.length() == 0) {
    errorMsg = "Empty value for \"targetFrequency\"";
    return false;
  }

  // Reject negative numbers or non-digit characters
  if (valueStr.startsWith("-")) {
    errorMsg = "targetFrequency must be non-negative";
    return false;
  }

  for (unsigned int i = 0; i < valueStr.length(); i++) {
    if (!isDigit(valueStr.charAt(i))) {
      errorMsg = "targetFrequency must be a valid integer in Hz";
      return false;
    }
  }

  // Parse as unsigned long and check against half DDS clock (Nyquist limit)
  unsigned long freq = strtoul(valueStr.c_str(), nullptr, 10);
  if (freq == 0 && valueStr != "0") {
    errorMsg = "targetFrequency out of range";
    return false;
  }

  if (freq > DDSClock / 2) {
    errorMsg = "targetFrequency exceeds Nyquist limit (DDSClock / 2)";
    return false;
  }

  parsedFreq = freq;
  return true;
}

void printNewFrequency(unsigned long freqHz) {
  double freqMHz = (double)freqHz / 1000000.0;
  Serial.print("New Freq");
  Serial.print(freqMHz, 6);
  Serial.println("MHz");
}

void handleSerialLine(const String &line) {
  unsigned long newFreq = 0;
  String errorMsg = "";

  if (!parseTargetFrequency(line, newFreq, errorMsg)) {
    reportError(errorMsg);
    return;
  }

  if (newFreq != targetFrequency) {
    targetFrequency = newFreq;
    setFrequency(targetFrequency, targetPhase);
    printNewFrequency(targetFrequency);
  }
}

void setup() {
  Serial.begin(9600);

  pinMode(DATA, OUTPUT);
  pinMode(CLOCK, OUTPUT);
  pinMode(FQ_UD, OUTPUT);
  pinMode(RST, OUTPUT);

  DDSReset();
  setFrequency(targetFrequency, targetPhase);
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      handleSerialLine(serialBuffer);
      serialBuffer = "";
    } else if (c != '\r') {
      serialBuffer += c;
      if (serialBuffer.length() > 128) {
        reportError("Input line too long");
        serialBuffer = "";
      }
    }
  }
}