import serial
import json
import time
import ssl
import paho.mqtt.client as mqtt

SERIAL_PORT = "/dev/ttyACM0" 
BAUD_RATE = 115200

# вся настройка подключения к брокеру (решил не делать через окружение, будет прямо в коде)
MQTT_BROKER = "192.168.1.165"
MQTT_PORT = 8883
MQTT_USERNAME = "projectCHERNIK"
MQTT_PASSWORD = "1234"
MQTT_CA_CERT = "/home/nick/Projects/sensors_UART/ca.crt"  # КТО БУДЕТ ПАБЛИШЕРОМ - НЕ ПРОСРИТЕ СЕРТИФИКАТ (просрали)

# Топики
MQTT_TOPIC_TEMPERATURE = "sensors/temperature"
MQTT_TOPIC_LIGHT = "sensors/light"
MQTT_TOPIC_SONAR = "sensors/sonar"
MQTT_TOPIC_DOOR = "sensors/door"
MQTT_TOPIC_END = "end"
# sensors/rfid  - распался на липовый мёд и плесень. Так что надо у других команд удалять в графиках инфу об этом


def make_mqtt_client():
    client = mqtt.Client()
    client.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD)
    client.tls_set(ca_certs=MQTT_CA_CERT,cert_reqs=ssl.CERT_NONE ,tls_version=ssl.PROTOCOL_TLSv1_2)
    client.tls_insecure_set(True)
    client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
    client.loop_start()
    return client


def main():
    ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)

    try:
        client = make_mqtt_client()
    except FileNotFoundError:
        print(f"[ERROR] не найден сертификат {MQTT_CA_CERT} - положи его рядом со скриптом")
        return
    except ssl.SSLError as e:
        print(f"[ERROR] TLS handshake не прошёл: {e}")
        print("проверь, что сертификат соответствует именно этому брокеру")
        return

    print(f"Слушаю {SERIAL_PORT} @ {BAUD_RATE}, публикую в {MQTT_BROKER}:{MQTT_PORT} (TLS)")

    while True:
        raw_line = ser.readline().decode("utf-8", errors="ignore").strip()
        if not raw_line:
            continue

        try:
            data = json.loads(raw_line)
        except json.JSONDecodeError:
            print(f"[WARN] не json, пропускаю: {raw_line}")
            continue

        # имена полей из ESP32 (temp/lux/dist) -> старые топики, под которые
        # уже настроены графики второй команды
        if "temp" in data:
            client.publish(MQTT_TOPIC_TEMPERATURE, f"{data['temp']:.2f}")
        if "lux" in data:
            client.publish(MQTT_TOPIC_LIGHT, f"{data['lux']:.2f}")
        if "dist" in data:
            client.publish(MQTT_TOPIC_SONAR, f"{data['dist']:.2f}")
        if "door" in data:
            client.publish(MQTT_TOPIC_DOOR, f"{data['door']}")
        client.publish(MQTT_TOPIC_END, " ")
        print(f"published: {data}")
    
    


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nостановлено")
    except serial.SerialException as e:
        print(f"[ERROR] проблема с serial-портом: {e}")
        print("проверь SERIAL_PORT - возможно esp32 не подключен или порт занят")
