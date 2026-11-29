#!/usr/bin/env python3
"""
OrganTrack - nodo IoT real sobre Raspberry Pi 5.

Punto 3: publica datos por MQTT en OrganTrackG1UDCnevera01.
Punto 4: se suscribe a OrganTrackG1UDCcmd01 y manda los actuadores (buzzer + LED).

IMPORTANTE: los pines de abajo ya estan rellenados segun tu esquematico (BCM).
"""

import json
import os
import time
from pathlib import Path

import paho.mqtt.client as mqtt
from gpiozero import Button, DigitalOutputDevice, PWMOutputDevice

# ---------------------------------------------------------------------------
# CONFIGURACION MQTT (la misma que ya usa Node-RED en data_nodered/flows.json)
# ---------------------------------------------------------------------------
BROKER = "test.mosquitto.org"
PORT = 1883
TOPIC_DATOS = "OrganTrackG1UDCnevera01"
TOPIC_CMD = "OrganTrackG1UDCcmd01"
CLIENT_ID = "organtrack-pi5-" + os.uname().nodename  # debe ser unico
PUBLICAR_CADA = 3  # segundos

# ---------------------------------------------------------------------------
# PINES SEGUN TU ESQUEMATICO (todos BCM; en Blinka, board.D4 = GPIO4)
#   MPU6050: SDA = GPIO2, SCL = GPIO3 (I2C hardware de la Pi)
#   DHT11:   GPIO4  -> pin fisico 7
#   Hall:    GPIO17 -> pin fisico 11
#   Buzzer:  GPIO18 -> pin fisico 12
#   Semáforo: Rojo = GPIO22 (fisico 15), Verde = GPIO23 (fisico 16),
#              Amarillo = GPIO27 (fisico 13)
#   Pulsador: GPIO24 -> pin fisico 18
# ---------------------------------------------------------------------------
PIN_HALL = 17          # sensor de apertura de tapa (efecto Hall)
PIN_BUZZER = 18        # buzzer pasivo (se suena con PWM)
PIN_ROJO = 22          # semáforo rojo
PIN_AMBAR = 27         # semáforo amarillo/Y
PIN_VERDE = 23         # semáforo verde/G
PIN_BOTON = 24         # pulsador

# El modulo semaforo de Keyestudio se enciende con nivel alto.
LED_ACTIVO_ALTO = True

# El modulo Hall suele dar 0 cuando el iman esta cerca (tapa cerrada).
# Si en tu modulo es al reves, cambia esta constante a False.
HALL_INVERTIDO = True

# DHT11: GPIO (BCM). OJO: en Adafruit Blinka, board.D4 = GPIO4 = pin fisico 7.
# (board.D7 seria GPIO7, NO el pin fisico 7.)
PIN_DHT = 4

# MPU6050 por I2C: SDA GPIO2 / SCL GPIO3.
# Activa I2C en la Pi con: sudo raspi-config -> Interface Options -> I2C
ACELE_I2C = True
DIR_MPU = 0x68

# Posicion fija de salida (CHUS). La Pi no lleva GPS en este montaje.
LAT = 42.8695
LON = -8.5682

# ---------------------------------------------------------------------------
# HARDWARE
# ---------------------------------------------------------------------------
hall = Button(PIN_HALL, pull_up=True, bounce_time=0.1)
boton = Button(PIN_BOTON, pull_up=True, bounce_time=0.2)
buzzer = PWMOutputDevice(PIN_BUZZER, frequency=1000, initial_value=0)
leds = {
    "rojo": DigitalOutputDevice(PIN_ROJO, initial_value=False),
    "ambar": DigitalOutputDevice(PIN_AMBAR, initial_value=False),
    "verde": DigitalOutputDevice(PIN_VERDE, initial_value=False),
}

# DHT11 (Adafruit Blinka: board.D4 = GPIO4 = pin fisico 7)
dht = None
if PIN_DHT is not None:
    try:
        import board
        import adafruit_dht

        dht = adafruit_dht.DHT11(getattr(board, "D%d" % PIN_DHT))
    except Exception as exc:  # si falla, el nodo sigue funcionando con el ultimo valor
        print("DHT11 no disponible: %s" % exc, flush=True)

# Acelerometro I2C opcional (MPU6050 / GY-521).
bus = None
if ACELE_I2C:
    from smbus2 import SMBus

    bus = SMBus(1)
    # El MPU6050 arranca en modo sleep (PWR_MGMT_1 = 0x40). Hay que despertarlo.
    bus.write_byte_data(DIR_MPU, 0x6B, 0x00)
    time.sleep(0.2)

# ---------------------------------------------------------------------------
# ESTADO (los valores quedan para que Node-RED no descarte el mensaje)
# ---------------------------------------------------------------------------
ESTADO_FILE = Path(__file__).with_name("estado.json")
ultimos = {
    "temperaturaOrgano": 4.0,
    "temperaturaHielo": 1.5,
    "humedad": 85.0,
    "aceleracion": 1.0,
}
estado_actuadores = {"buzzer": False, "led": "verde"}


def cargar_inicio_isquemia():
    """Guarda el instante de inicio para que no se reinicie al reiniciar la Pi."""
    try:
        if ESTADO_FILE.exists():
            return int(json.loads(ESTADO_FILE.read_text())["inicioIsquemia"])
    except Exception:
        pass
    inicio = int(time.time() * 1000)
    ESTADO_FILE.write_text(json.dumps({"inicioIsquemia": inicio}))
    return inicio


INICIO_ISQUEMIA = cargar_inicio_isquemia()


# ---------------------------------------------------------------------------
# LECTURA DE SENSORES
# ---------------------------------------------------------------------------
def leer_dht():
    if dht is None:
        return ultimos["temperaturaOrgano"], ultimos["humedad"]
    try:
        temp = dht.temperature
        hum = dht.humidity
        if temp is not None and hum is not None:
            ultimos["temperaturaOrgano"] = temp
            ultimos["humedad"] = hum
    except RuntimeError as exc:
        print("DHT11 leyendo... %s" % exc, flush=True)
    except Exception as exc:
        print("DHT11 error: %s" % exc, flush=True)
    return ultimos["temperaturaOrgano"], ultimos["humedad"]


def leer_temperatura_hielo():
    # El LM35 es analogico y la Pi 5 no tiene ADC.
    # Si usas MCP3008/ADS1115, sustituye esta funcion por la lectura real.
    return ultimos["temperaturaHielo"]


def leer_tapa_abierta():
    cerrada = hall.is_pressed
    return (not cerrada) if HALL_INVERTIDO else cerrada


def leer_aceleracion():
    if bus is None:
        return ultimos["aceleracion"]
    try:
        reg = bus.read_i2c_block_data(DIR_MPU, 0x3B, 6)
        ejes = []
        for i in (0, 2, 4):
            valor = (reg[i] << 8) | reg[i + 1]
            if valor >= 0x8000:
                valor -= 0x10000
            ejes.append(valor / 16384.0)
        ultimos["aceleracion"] = sum(v * v for v in ejes) ** 0.5
    except Exception as exc:
        print("MPU6050 error: %s" % exc, flush=True)
    return ultimos["aceleracion"]


# ---------------------------------------------------------------------------
# ACTUADORES (comandos que llegan desde Node-RED)
# ---------------------------------------------------------------------------
COLORES = ("verde", "ambar", "rojo")
ALIAS_COLORES = {"amarillo": "ambar", "yellow": "ambar"}  # "Avisar equipo" usa "amarillo"


def normalizar_color(color):
    return ALIAS_COLORES.get(color, color)


def aplicar_orden(orden):
    global estado_actuadores
    buzzer_on = bool(orden["buzzer"])
    color = normalizar_color(orden["led"])

    buzzer.value = 0.5 if buzzer_on else 0
    for nombre, salida in leds.items():
        encendido = (nombre == color) if LED_ACTIVO_ALTO else (nombre != color)
        salida.value = 1 if encendido else 0

    estado_actuadores = {"buzzer": buzzer_on, "led": color}
    print("Orden aplicada -> buzzer=%s, LED=%s" % (buzzer_on, color), flush=True)


def orden_valida(orden):
    return (
        isinstance(orden, dict)
        and isinstance(orden.get("buzzer"), bool)
        and normalizar_color(orden.get("led")) in COLORES
    )


def on_connect(client, userdata, flags, reason_code, properties):
    print("Conectado al broker MQTT (%s)" % reason_code, flush=True)
    client.subscribe(TOPIC_CMD, qos=0)
    print("Suscrito a %s" % TOPIC_CMD, flush=True)


def on_message(client, userdata, msg):
    try:
        orden = json.loads(msg.payload.decode("utf-8"))
    except Exception:
        print("Mensaje no JSON descartado: %r" % msg.payload, flush=True)
        return
    if orden_valida(orden):
        aplicar_orden(orden)
    else:
        print("Orden descartada por formato: %r" % (orden,), flush=True)


def boton_pulsado():
    print("Pulsador: entrega confirmada en la caja", flush=True)


boton.when_pressed = boton_pulsado


# ---------------------------------------------------------------------------
# PUBLICACION
# ---------------------------------------------------------------------------
def publicar(client):
    temp_organo, humedad = leer_dht()
    datos = {
        "id": "nevera01",
        "organo": "corazon",
        "ts": int(time.time() * 1000),
        "inicioIsquemia": INICIO_ISQUEMIA,
        "temperaturaOrgano": round(float(temp_organo), 2),
        "temperaturaHielo": round(float(leer_temperatura_hielo()), 2),
        "humedad": round(float(humedad), 1),
        "tapaAbierta": bool(leer_tapa_abierta()),
        "aceleracion": round(float(leer_aceleracion()), 2),
        "lat": LAT,
        "lon": LON,
        "buzzer": estado_actuadores["buzzer"],
        "led": estado_actuadores["led"],
    }
    client.publish(TOPIC_DATOS, json.dumps(datos), qos=0)
    print("Publicado: %s" % json.dumps(datos), flush=True)


def main():
    aplicar_orden(estado_actuadores)

    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=CLIENT_ID)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect_async(BROKER, PORT, keepalive=60)
    client.loop_start()  # reconexion automatica

    print("Nodo OrganTrack arrancado. Ctrl+C para salir.", flush=True)
    try:
        while True:
            publicar(client)
            time.sleep(PUBLICAR_CADA)
    except KeyboardInterrupt:
        print("Saliendo...", flush=True)
    finally:
        client.loop_stop()
        client.disconnect()
        if dht is not None:
            dht.exit()  # libera la cola de mensajes de Blinka (evita error al salir)
        buzzer.close()
        for salida in leds.values():
            salida.close()
        hall.close()
        boton.close()


if __name__ == "__main__":
    main()
