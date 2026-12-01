#include <SoftwareSerial.h>

SoftwareSerial bt_serial(0, 1); // Arduino RX, TX
//---LFS/RFS mode---
#define MODE_LFS 0
#define MODE_RFS 1
// 출발할 때는 왼쪽 우선. 암막을 만날 때마다 LFS와 RFS를 교대한다.
int g_searchmode=MODE_LFS;
//---조도 센서모듈 ---
#define LIGHT_PIN A3 // 조도 모듈 DO를 디지털 입력으로 읽는다. 어두우면 HIGH.
const int Light_Threshold=200;
const int LED_PIN = 12; // 외부 LED 사용 시 연결 핀으로 변경
// 직진 구간에서 블루투스 '1'로 정지한 뒤 '2'를 받으면 구간 3으로 전환한다.
bool section3Started = false;
// --- 모터 드라이버 핀 설정 ---
#define ENA 6
#define EN1 7
#define EN2 3
#define EN3 4
#define EN4 2
#define ENB 5

// --- 속도 변수 설정 ---
int speed = 80;
int speedlow = 80;
int speedhigh = 200;

// --- 라인트레이서 센서 핀 설정 ---
#define LT_MODULE_L A1
#define LT_MODULE_F A2
#define LT_MODULE_R A0

// --- 차량 동작 상태 정의 ---
#define CAR_DIR_STOP    0
#define CAR_DIR_FORWARD 1
#define CAR_DIR_LEFT    2
#define CAR_DIR_RIGHT   3
#define CAR_DIR_UTURN   4
// 현재 차량 동작
int g_carDirection = CAR_DIR_STOP;

// 선을 모두 놓쳤을 때 복구에 쓸 방향. 좌우뿐 아니라 직진과 초기 정지도 저장한다.
int g_lastLineDirection = CAR_DIR_STOP;

// 직진 중 000이 이 시간 동안 지속될 때만 유턴한다. 실차에서 조정할 값이다.
const unsigned long LINE_LOST_CONFIRM_MS = 300;
bool lineLossPending = false;
unsigned long lineLostSince = 0;

// --- 센서 감지 함수 ---
bool lt_isLeft() {
  int ret = analogRead(LT_MODULE_L);

  Serial.print("left: ");
  Serial.println(ret);

  return ret > 150;
}

bool lt_isRight() {
  int ret = analogRead(LT_MODULE_R);

  Serial.print("right: ");
  Serial.println(ret);

  return ret > 150;
}

bool lt_isForward() {
  int ret = analogRead(LT_MODULE_F);

  Serial.print("forward: ");
  Serial.println(ret);

  return ret > 50;
}
void stopmotors(){
  digitalWrite(EN1,LOW);
  digitalWrite(EN2,LOW);
  analogWrite(ENA,0);
  digitalWrite(EN3,LOW);
  digitalWrite(EN4,LOW);
  analogWrite(ENB,0);
  delay(20);
}
// 블루투스 앱에서 보낸 문자 '1'(정지), '2'(재출발)를 읽는다.
// 개행과 그 외 문자는 건너뛴다. 수신 버퍼가 비어 있으면 즉시 0을 반환한다.
char readBluetooth() {
  while (bt_serial.available()) {
    char cmd = bt_serial.read();
    if (cmd == '1' || cmd == '2') return cmd;
  }
  return 0;
}

// 평소에는 암막과 블루투스를 한 번 확인하고 바로 돌아간다.
// 암막을 감지했거나 '1'을 받았다면 do...while 안에서 두 입력을 계속 확인한다.
// 두 조건이 겹치면 암막이 제거되고 '2'도 들어와야 주행을 재개할 수 있다.
void waitForRoad() {
  // static이므로 함수가 끝나도 제거까지 확인한 암막 수를 기억한다.
  static byte covers = 0;
  // covered는 암막 정지, stopped는 블루투스 정지 상태다.
  bool covered = false, stopped = false;
  unsigned long lastDark = 0; // 마지막으로 조도 입력이 HIGH였던 시각

  do {
    char cmd = readBluetooth();
    if (cmd == '1') {
      stopped = true;
      digitalWrite(LED_PIN, HIGH);
    } else if (cmd == '2' && stopped) {
      // 블루투스로 정지한 상태에서 받은 '2'가 구간 3 시작 신호다.
      stopped = false;
      section3Started = true;
      digitalWrite(LED_PIN, LOW);
    }

    // 구간 1의 첫 두 암막을 처리한다. 구간 3에서는 새 암막을 감지하지 않는다.
    if (analogRead(LIGHT_PIN) >= Light_Threshold && covers < 2 && !section3Started) {
      if (!covered) {
        // 처음 HIGH를 읽은 순간에만 모드를 전환한다.
        // 계속 가려져 있는 동안에는 covered가 true라서 다시 바뀌지 않는다.
        covered = true;
        g_searchmode = (g_searchmode == MODE_LFS) ? MODE_RFS : MODE_LFS;
      }
      lastDark = millis();
    } else if (covered && millis() - lastDark >= 100) {
      // HIGH가 100ms 동안 다시 나오지 않아야 암막 제거로 처리한다.
      // 암막 횟수는 진입할 때가 아니라 제거가 확인됐을 때 올린다.
      covered = false;
      ++covers;   
    }

    if (covered || stopped) {
      // 정지한 시간은 직진 중 선을 놓친 시간에 포함하지 않는다.
      lineLossPending = false;
      // 두 모터의 PWM을 0으로 내려 정지한다.
      analogWrite(ENA, 0);
      analogWrite(ENB, 0);
      delay(2);
    }
  } while (covered || stopped);
}

void Goforward(){
    Serial.println("Forward");

    digitalWrite(EN1, HIGH);
    digitalWrite(EN2, LOW);
    analogWrite(ENA, speed);

    digitalWrite(EN3, HIGH);
    digitalWrite(EN4, LOW);
    analogWrite(ENB, speed);
    
    //delay(50);
    //stopmotors();
}
void Goright(){
    Serial.println("RIGHT");

    digitalWrite(EN1, LOW);
    digitalWrite(EN2, HIGH);
    analogWrite(ENA, speedlow);

    digitalWrite(EN3, HIGH);
    digitalWrite(EN4, LOW);
    analogWrite(ENB, speedhigh);
    delay(200);
}
void Goleft(){
    Serial.println("LEFT");

    digitalWrite(EN1, HIGH);
    digitalWrite(EN2, LOW);
    analogWrite(ENA, speedhigh);

    digitalWrite(EN3, LOW);
    digitalWrite(EN4, HIGH);
    analogWrite(ENB, speedlow);
    delay(200);
    
}
void Goturn(){
    Serial.println("Call Goturn");
    digitalWrite(EN1, HIGH);
    digitalWrite(EN2, LOW);
    analogWrite(ENA, speedhigh);

    digitalWrite(EN3, LOW);
    digitalWrite(EN4, HIGH);
    analogWrite(ENB, speedhigh);
    // 회전 중에 세 센서를 다시 읽어, 어느 쪽이든 선을 찾으면 종료한다.
    while (!(lt_isLeft() || lt_isForward() || lt_isRight())) {
    }
    stopmotors();
}

// --- 센서 입력에 따른 방향 갱신 ---
void lt_mode_update() {
  bool ll = lt_isLeft();
  bool ff = lt_isForward();
  bool rr = lt_isRight();

  // 000: 직진 중 잠깐 선을 놓치면 짧게 직진하며 센서를 다시 읽는다.
  // 직전 기록이 좌우 방향이면 그쪽으로 선을 찾고, 초기값이면 정지한다.
  if (!ll && !ff && !rr) {
    if (g_lastLineDirection == CAR_DIR_FORWARD) {
      unsigned long now = millis();
      if (!lineLossPending) {
        lineLossPending = true;
        lineLostSince = now; // 첫 000에서만 시간 기록
      }

      if (now - lineLostSince >= LINE_LOST_CONFIRM_MS) {
        g_carDirection = CAR_DIR_UTURN;
        lineLossPending = false;
      } else {
        g_carDirection = CAR_DIR_FORWARD;
      }
    } else {
      g_carDirection = g_lastLineDirection;
    }
    return;
  }

  // 센서 하나라도 다시 선을 감지하면 다음 000은 처음부터 센다.
  lineLossPending = false;

  // LFS는 왼쪽 → 직진 → 오른쪽, RFS는 오른쪽 → 직진 → 왼쪽 순이다.
  // 여기서 선택한 방향을 아래 car_update()에서 모터 동작으로 바꾼다.
  if (ll && g_searchmode == MODE_LFS)       g_carDirection = CAR_DIR_LEFT;
  else if (rr && g_searchmode == MODE_RFS)  g_carDirection = CAR_DIR_RIGHT;
  else if (ff)                              g_carDirection = CAR_DIR_FORWARD;
  else if (ll)                              g_carDirection = CAR_DIR_LEFT;
  else                                      g_carDirection = CAR_DIR_RIGHT;

  // 이번에 실제로 움직일 방향과, 선을 잃었을 때 찾을 방향은 다를 수 있다.
  // 예: RFS에서 110이면 직진하지만 왼쪽 선을 기록해 두고, 다음이 000이면 왼쪽을 찾는다.
  if (ll && !rr)      g_lastLineDirection = CAR_DIR_LEFT;
  else if (rr && !ll) g_lastLineDirection = CAR_DIR_RIGHT;
  else                g_lastLineDirection = g_carDirection;
}

// --- 차량 구동 함수 ---
void car_update() {
  Serial.print("Car update: ");
  Serial.println(g_carDirection);

  if (g_carDirection == CAR_DIR_FORWARD) {
    Goforward();
  }

  else if (g_carDirection == CAR_DIR_RIGHT) {
    stopmotors();
    Goright();
    
    
  }

  else if (g_carDirection == CAR_DIR_LEFT) {
    stopmotors();
    Goleft();
  }
  else if (g_carDirection == CAR_DIR_UTURN){
    Goturn();
    g_lastLineDirection = CAR_DIR_LEFT; // 미정렬 시 같은 방향으로 라인 복구
  }

  else if (g_carDirection == CAR_DIR_STOP) {
    Serial.println("Stop");

    analogWrite(ENA, 0);
    analogWrite(ENB, 0);
  }
}

void setup() {
  Serial.begin(9600);
  bt_serial.begin(9600);
  pinMode(LIGHT_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  pinMode(ENA, OUTPUT);
  pinMode(EN1, OUTPUT);
  pinMode(EN2, OUTPUT);

  pinMode(ENB, OUTPUT);
  pinMode(EN3, OUTPUT);
  pinMode(EN4, OUTPUT);

  pinMode(LT_MODULE_L, INPUT);
  pinMode(LT_MODULE_F, INPUT);
  pinMode(LT_MODULE_R, INPUT);
}


void loop() {
  // 주행 전에 암막과 블루투스를 확인한다.
  waitForRoad();

  if (section3Started) {
    stopmotors();
    Serial.println("Section 3 start");
    while (true) { delay(20); } // 구간 3 주행 코드가 추가될 자리
  }

  // 현재 센서값으로 방향을 먼저 판단
  lt_mode_update();

  // 판단 결과를 바로 모터에 반영
  car_update();
}