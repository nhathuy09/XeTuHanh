#include <ESP32Servo.h>
#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <PubSubClient.h>
// const char * ssid="GDU-Core";                                                       
// const char * password="GDU2024@371NK@";
// const char* ssid = "OngNgoai";
// const char* password = "0913858753";
const char * ssid="Van Ut_Lau 4-5";
const char * password="vanut1978@";
const char * mqtt_server="192.168.1.8";
const char *mqtt_id="esp32_id";
const char *topic_publish="car/mode";
const char*topic_status="publish/status";
const char *topic_subcrisbe="to-esp32";
WiFiClient espClient;
PubSubClient client(espClient);
String mode="manual";

Servo myServo;
const int SERVO_PIN = 15;

const int IN1 = 26, IN2 = 25, ENA = 14; // Motor A
const int IN3 = 33, IN4 = 32, ENB = 27; // Motor B

const int TRIG_PIN = 5, ECHO_PIN = 18;

int baseSpeed = 200;
int distThreshold = 35;

unsigned long lastScanTime = 0;
unsigned long scanInterval = 500; 
int distLeft = -1, distRight = -1;

enum State {RUN,BACKING, SCAN_LEFT, SCAN_RIGHT, DECIDE,TURNING};
State state = RUN;
unsigned long turnStart = 0;
unsigned long turnDuration = 500;

//==============hàm callback============
void callback(char* topic, byte* payload, unsigned int length){

  String message="";
  for(unsigned int i=0;i < length;i++){
    message+=(char)payload[i];
  }
  Serial.print("message:[ ");
  Serial.print(message);
  Serial.println(" ]");
  
  if (message=="auto"){
     mode="auto";
     client.publish(topic_publish, "Switched to Auto mode");
     stopMotors();
  } else if(message=="manual") {
    mode="manual";
    client.publish(topic_publish, "Switched to MANUAL mode");
    stopMotors();
  }
 else if(mode=="manual"){
  if(message=="forward") driveForward();
  else if(message=="left") spinLeft();
  else if(message=="right") spinRight();
  else if(message=="stop") stopMotors();
  else if(message=="back") driveback();
 }
 else if(mode=="auto"){
  client.publish(topic_publish,"Ignored because mode=Auto");
 }
 else if(mode="Camera")
  

}
//hàm kết nối wifi
void reconnectWifi(){
  WiFi.begin(ssid,password);
  Serial.println("Connecting to wifi....");
  while(WiFi.status() != WL_CONNECTED){
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n wifi connected");
  Serial.print("Local IP: ");
  Serial.print(WiFi.localIP());
}
// //hàm kết nối MQTT
void reconnectMQTT(){
  while(!client.connected()){
    Serial.println("Connecting MQTT...");
    if(client.connect(mqtt_id)){
      Serial.println("Connected MQTT");
      client.subscribe(topic_subcrisbe);
      client.publish(topic_publish,"Đã kết nối wifi thành công");
      client.publish(topic_publish,"Đã kết nối MQTT");
    }else{
       Serial.print(" failed, rc=");
      Serial.println(client.state());
      delay(2000);
    }
  }
}
void setup() {
  Serial.begin(115200);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);


  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);


  myServo.attach(SERVO_PIN);
  myServo.write(80);
  reconnectWifi();
  //kết nối mqtt
  client.setServer(mqtt_server,1883);
  client.setCallback(callback);
}

void loop() {
  static unsigned long lastWifiAttempt = 0;
  if (WiFi.status() != WL_CONNECTED && millis() - lastWifiAttempt > 8000) {
    lastWifiAttempt = millis();
    reconnectWifi();
  }
  static unsigned long lastMQTTAtempt = 0;
  if (!client.connected() && millis() - lastMQTTAtempt > 5000) {
    lastMQTTAtempt = millis();
    reconnectMQTT();
  }
  client.loop();
if (mode == "auto") {

  int dist = readSonar();
  // gửi giá trị dist lên server
  String distStr = String(dist);
  client.publish(topic_status, distStr.c_str());

  switch (state) {
    case RUN:
      if (dist > 0 && dist < distThreshold) {
        stopMotors();
        driveback(); // Lùi lại
        turnStart = millis();
        turnDuration = 1000;
        state = BACKING;
      } else {
        driveForward();
      }
      break;

    case BACKING:
      if (millis() - turnStart >= turnDuration) {
        stopMotors();
        myServo.write(130); // Quay trái
        lastScanTime = millis();
        state = SCAN_LEFT;
      }
      break;

    case SCAN_LEFT:
      if (millis() - lastScanTime >= scanInterval) {
        distLeft = readSonar();
        myServo.write(30); // Quay phải
        lastScanTime = millis();
        state = SCAN_RIGHT;
      }
      break;

    case SCAN_RIGHT:
      if (millis() - lastScanTime >= scanInterval) {
        distRight = readSonar();
        myServo.write(80); // Quay về giữa
        lastScanTime = millis();
        state = DECIDE;
      }
      break;

    case DECIDE:
      if (millis() - lastScanTime >= 400) {
        if (distLeft > distRight) {
          spinLeft();
        } 
        else if (distRight > distLeft ) spinRight();
        else {
          driveback();
        }
        turnStart = millis();
        turnDuration = 2000;
        state = TURNING;
      }
      break;

    case TURNING:
      if (millis() - turnStart >= turnDuration) {
        stopMotors();
        state = RUN;
      }
      break;
  }
}
  else if(mode=="manual"){
    myServo.write(95);
  }
}


void driveForward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  analogWrite(ENA, baseSpeed);
  analogWrite(ENB, baseSpeed);
}
void driveback(){
  digitalWrite(IN1,LOW);digitalWrite(IN2,HIGH);
  digitalWrite(IN3,LOW);digitalWrite(IN4,HIGH);
  analogWrite(ENA, baseSpeed);
  analogWrite(ENB, baseSpeed);
}
void spinRight() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);  digitalWrite(IN4, LOW);
  analogWrite(ENA, baseSpeed);
  analogWrite(ENB, baseSpeed);
}
void spinLeft() {
  digitalWrite(IN1, HIGH);  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
  analogWrite(ENA, baseSpeed);
  analogWrite(ENB, baseSpeed);
}
void stopMotors() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}
int readSonar() {
  digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000UL);
  if (duration == 0) return -1;
  return duration / 58;
}
