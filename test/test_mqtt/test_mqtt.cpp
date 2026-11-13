// The printer-report parser: what state it derives from real-shaped MQTT messages.
// (What the strip then does is covered in test_runtime.)
#include <unity.h>
#include "../harness.h"

void setUp() { freshDevice(); }
void tearDown() {}

void test_door_bit_23_opens_and_closes() {
  doorOpen();
  TEST_ASSERT_TRUE(printerVariables.doorOpen);
  advance(5000);
  doorClose();
  TEST_ASSERT_FALSE(printerVariables.doorOpen);
}
void test_gcode_state_is_ignored_for_3s_after_a_command() {
  msg("{\"print\":{\"command\":\"pause\"}}");
  TEST_ASSERT_EQUAL_STRING("PAUSE", printerVariables.gcodeState.c_str());
  advance(1000);
  msg("{\"print\":{\"gcode_state\":\"RUNNING\"}}");    // the slower status report lags
  TEST_ASSERT_EQUAL_STRING("PAUSE", printerVariables.gcodeState.c_str());
  gcode("RUNNING", 0);
  TEST_ASSERT_EQUAL_STRING("RUNNING", printerVariables.gcodeState.c_str());
}
void test_hms_override_clears_with_debug_logging_off() {
  // front cover removed: HMS_0300_1200_0002_0001 -> override stage 17
  msg("{\"print\":{\"hms\":[{\"attr\":50336256,\"code\":131073}]}}");
  TEST_ASSERT_EQUAL(17, printerVariables.overridestage);
  msg("{\"print\":{\"hms\":[]}}");
  TEST_ASSERT_EQUAL(999, printerVariables.overridestage); // was stuck at 17 in 2.3.0
}
void test_hms_ignore_list_from_the_settings_is_respected() {
  settings.hmsIgnore = "HMS_0300-1200-0002-0001"; lightsSettingsChanged(); lightsLoop();
  msg("{\"print\":{\"hms\":[{\"attr\":50336256,\"code\":131073}]}}");
  TEST_ASSERT_EQUAL(999, printerVariables.overridestage);
  TEST_ASSERT_EQUAL_STRING("", printerVariables.parsedHMSlevel.c_str());
}
void test_chamber_light_report_and_system_command() {
  printerLight(false);
  TEST_ASSERT_FALSE(printerVariables.printerledstate);
  msg("{\"system\":{\"command\":\"ledctrl\",\"led_mode\":\"on\"}}");
  TEST_ASSERT_TRUE(printerVariables.printerledstate);
}
void test_chamber_light_publish_is_queued_for_the_mqtt_task() {
  controlChamberLight(true);
  TEST_ASSERT_EQUAL(1, pendingChamberLight);
  TEST_ASSERT_EQUAL(0, (int)fake::published.size()); // not sent from this task
  publishChamberLight(true);
  TEST_ASSERT_EQUAL(1, (int)fake::published.size());
  TEST_ASSERT_NOT_EQUAL(-1, (int)fake::published[0].payload.find("\"led_mode\":\"on\""));
}
void test_ignored_command_messages_change_nothing() {
  msg("{\"print\":{\"command\":\"gcode_line\"}}");
  TEST_ASSERT_EQUAL(0, fake::writes);
}
void test_printer_changes_count_as_activity() {
  advance(5 * 60000);
  gcode("IDLE", 2);                                   // stage change only
  TEST_ASSERT_UINT32_WITHIN(20, millis(), lastActivityMs);   // (msg runs one loop pass after)
}

static void tryToConnect() {
  strcpy(printerConfig.printerIP, "192.0.2.10"); strcpy(printerConfig.serialNumber, "TESTSERIAL0001");
  strcpy(printerConfig.accessCode, "12345678");
  fake::mqttConnected = false; fake::mqttLogins = 0; printerVariables.online = false; printerVariables.everConnected = false;
  mqttattempt = 0; mqttRetryDelay = 0; advance(60000);
  connectMqtt();
}
void test_access_code_not_sent_to_an_unverified_printer() {
  fake::tlsAnswers = true;                       // something answers, its certificate doesn't verify
  tryToConnect();
  TEST_ASSERT_EQUAL(0, fake::mqttLogins);
  TEST_ASSERT_TRUE(printerVariables.certRejected);
  TEST_ASSERT_EQUAL(MQTT_RETRY_MIN_MS, mqttRetryDelay);   // backs off like any failed attempt
  lightsUpdate();
  TEST_ASSERT_EQUAL(v2::RS_CERT_REJECTED, lastDecision.reason);
}
void test_no_answer_is_not_a_failed_check() {
  fake::tlsAnswers = false;
  tryToConnect();
  TEST_ASSERT_EQUAL(0, fake::mqttLogins);
  TEST_ASSERT_FALSE(printerVariables.certRejected);
  fake::tlsAnswers = true;
}
void test_a_verified_printer_gets_the_code_once() {
  fake::certOk = true;
  tryToConnect();
  TEST_ASSERT_EQUAL(1, fake::mqttLogins);
  TEST_ASSERT_EQUAL(1, fake::tlsConnects);                    // PubSubClient reused the checked connection
  TEST_ASSERT_FALSE(printerVariables.certRejected);
  TEST_ASSERT_TRUE(printerVariables.everConnected);
}
void test_code_not_sent_if_the_checked_connection_drops() {
  // Checked, then gone before the login: PubSubClient would open its own, unchecked, connection.
  fake::certOk = true; fake::dropsAfterHandshake = true;
  tryToConnect();
  TEST_ASSERT_EQUAL(0, fake::mqttLogins);
  TEST_ASSERT_EQUAL(1, fake::tlsConnects);                    // no second, unchecked connection
}
void test_stopping_twice_closes_nothing_else() {
  // core 2.0.17 leaves the socket number at 0 after stop(); a second stop() closed descriptor 0.
  GuardedTlsClient c;
  c.connect(IPAddress(), 8883);
  c.stop(); c.stop();
  TEST_ASSERT_EQUAL(1, fake::socketCloses);
  { GuardedTlsClient d; d.connect(IPAddress(), 8883); d.stop(); }   // and the destructor
  TEST_ASSERT_EQUAL(2, fake::socketCloses);
}
void test_guard_refuses_both_kinds_of_connect() {
  GuardedTlsClient c; c.allowConnect = false;
  TEST_ASSERT_EQUAL(0, c.connect(IPAddress(), 8883));
  TEST_ASSERT_EQUAL(0, c.connect("printer", 8883));
  TEST_ASSERT_EQUAL(0, fake::tlsConnects);
  c.allowConnect = true;
  TEST_ASSERT_EQUAL(1, c.connect(IPAddress(), 8883));
}
void test_with_the_check_off_the_code_is_sent() {
  settings.checkPrinterCert = false;
  printerVariables.certRejected = true;          // from an earlier attempt
  tryToConnect();
  TEST_ASSERT_EQUAL(1, fake::mqttLogins);
  TEST_ASSERT_FALSE(printerVariables.certRejected);
}

// Camera re-meter (requested by lights.h, sent by the MQTT task).
static const char *CAMERA_GONE = "{\"print\":{\"hms\":[{\"attr\":83886336,\"code\":131074}]}}"; // HMS_0500_0100_0002_0002
void test_camera_resolution_is_read_from_reports() {
  TEST_ASSERT_EQUAL_STRING("", printerVariables.cameraResolution.c_str());
  msg("{\"print\":{\"ipcam\":{\"ipcam_record\":\"enable\",\"resolution\":\"1080p\"}}}");
  TEST_ASSERT_EQUAL_STRING("1080p", printerVariables.cameraResolution.c_str());
  msg("{\"print\":{\"stg_cur\":0}}");                  // reports without it keep it
  TEST_ASSERT_EQUAL_STRING("1080p", printerVariables.cameraResolution.c_str());
}
void test_remeter_switches_resolution_and_back() {
  printerVariables.cameraResolution = "1080p";
  requestCameraRemeter();
  TEST_ASSERT_EQUAL(0, (int)fake::published.size());    // not sent from this task
  cameraRemeterStep();
  TEST_ASSERT_EQUAL(1, (int)fake::published.size());
  TEST_ASSERT_NOT_EQUAL(-1, (int)fake::published[0].payload.find("\"ipcam_resolution_set\""));
  TEST_ASSERT_NOT_EQUAL(-1, (int)fake::published[0].payload.find("\"resolution\":\"720p\""));
  advance(7000); cameraRemeterStep();
  TEST_ASSERT_EQUAL(1, (int)fake::published.size());
  advance(1000); cameraRemeterStep();
  TEST_ASSERT_EQUAL(2, (int)fake::published.size());
  TEST_ASSERT_NOT_EQUAL(-1, (int)fake::published[1].payload.find("\"resolution\":\"1080p\""));
  advance(60000); cameraRemeterStep();
  TEST_ASSERT_EQUAL(2, (int)fake::published.size());    // nothing more
}
void test_remeter_hides_only_its_own_camera_code() {
  msg(CAMERA_GONE);                                     // no re-meter running: a real fault
  TEST_ASSERT_EQUAL_STRING("Serious", printerVariables.parsedHMSlevel.c_str());
  msg("{\"print\":{\"hms\":[]}}");
  printerVariables.cameraResolution = "720p";
  requestCameraRemeter(); cameraRemeterStep();
  advance(3000); msg(CAMERA_GONE);
  TEST_ASSERT_EQUAL_STRING("", printerVariables.parsedHMSlevel.c_str());
  msg("{\"print\":{\"hms\":[{\"attr\":50336256,\"code\":131073}]}}"); // a different fault still shows
  TEST_ASSERT_EQUAL_STRING("Serious", printerVariables.parsedHMSlevel.c_str());
  msg("{\"print\":{\"hms\":[]}}");
  advance(6000); cameraRemeterStep();                   // switched back; quiet for 20 s more
  advance(19000); msg(CAMERA_GONE);
  TEST_ASSERT_EQUAL_STRING("", printerVariables.parsedHMSlevel.c_str());
  advance(2000); msg(CAMERA_GONE);                      // still missing after that: a real fault
  TEST_ASSERT_EQUAL_STRING("Serious", printerVariables.parsedHMSlevel.c_str());
}
void test_remeter_skips_printers_without_a_known_resolution() {
  requestCameraRemeter(); cameraRemeterStep();          // never reported one
  printerVariables.cameraResolution = "4K";
  requestCameraRemeter(); cameraRemeterStep();          // a value we don't know how to toggle
  TEST_ASSERT_EQUAL(0, (int)fake::published.size());
}
void test_remeter_switch_back_waits_for_the_connection() {
  printerVariables.cameraResolution = "1080p";
  requestCameraRemeter(); cameraRemeterStep();
  advance(30000);                                       // disconnected: the task doesn't call the step
  cameraRemeterStep();                                  // reconnected
  TEST_ASSERT_EQUAL(2, (int)fake::published.size());
  TEST_ASSERT_NOT_EQUAL(-1, (int)fake::published[1].payload.find("\"resolution\":\"1080p\""));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_door_bit_23_opens_and_closes);
  RUN_TEST(test_gcode_state_is_ignored_for_3s_after_a_command);
  RUN_TEST(test_hms_override_clears_with_debug_logging_off);
  RUN_TEST(test_hms_ignore_list_from_the_settings_is_respected);
  RUN_TEST(test_chamber_light_report_and_system_command);
  RUN_TEST(test_chamber_light_publish_is_queued_for_the_mqtt_task);
  RUN_TEST(test_camera_resolution_is_read_from_reports);
  RUN_TEST(test_remeter_switches_resolution_and_back);
  RUN_TEST(test_remeter_hides_only_its_own_camera_code);
  RUN_TEST(test_remeter_skips_printers_without_a_known_resolution);
  RUN_TEST(test_remeter_switch_back_waits_for_the_connection);
  RUN_TEST(test_ignored_command_messages_change_nothing);
  RUN_TEST(test_printer_changes_count_as_activity);
  RUN_TEST(test_access_code_not_sent_to_an_unverified_printer);
  RUN_TEST(test_no_answer_is_not_a_failed_check);
  RUN_TEST(test_a_verified_printer_gets_the_code_once);
  RUN_TEST(test_code_not_sent_if_the_checked_connection_drops);
  RUN_TEST(test_stopping_twice_closes_nothing_else);
  RUN_TEST(test_guard_refuses_both_kinds_of_connect);
  RUN_TEST(test_with_the_check_off_the_code_is_sent);
  return UNITY_END();
}
