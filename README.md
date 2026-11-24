# OrganTrack

<p align="justify">
Un órgano para trasplante sale del hospital donante en una nevera con hielo y tiene pocas horas para llegar al receptor; en el caso del corazón, unas cuatro. Mientras dura el viaje nadie sabe con certeza a qué temperatura va, si alguien ha abierto la tapa o si la caja se ha llevado un golpe.
</p>

<p align="justify">
OrganTrack es esa misma nevera con una Raspberry Pi 5 dentro. Mide la temperatura y la humedad junto al órgano, las aperturas de la tapa y la aceleración, y manda cada lectura por MQTT a un Node-RED en la nube. Allí se lleva la cuenta del tiempo de isquemia, se estima cuánto falta para llegar al hospital con las rutas de OpenStreetMap y se mira qué tiempo hace en la carretera con OpenWeatherMap. Si algo se sale de rango, la caja pita y el semáforo pasa a rojo.
</p>

## Hardware

<div align="center">

| Elemento | Para qué |
|---|---|
| Raspberry Pi 5 de 8 GB (Hutopi) | Nodo central de la nevera |
| DHT11 (Keyestudio) | Temperatura y humedad junto al órgano |
| Sensor Hall KS0020 (Keyestudio) | Apertura de la tapa |
| MPU-6050 (GY-521) | Golpes y caídas |
| Pulsador | Confirmar la entrega |
| Buzzer pasivo y módulo semáforo (Keyestudio) | Avisos en la propia caja |
| Lector RFID/NFC (pendiente) | Traspasos de custodia |

</div>

## Cómo va quedando

<p align="justify">
Primera versión de la arquitectura. La nevera todavía es un nodo simulado dentro de Node-RED que publica los mismos datos que dará el hardware real.
</p>

![Arquitectura](assets/arquitectura.png)

<p align="justify">
Panel de seguimiento durante un traslado simulado entre el CHUS y el CHUAC.
</p>

![Dashboard](assets/dashboard.png)

<br>

<hr>

<p align="center"><sub>Novas Arquitecturas e Paradigmas IoT, Máster Universitario en Internet das Cousas. Grupo 1 (UDC).</sub></p>
