# OrganTrack

<p align="justify">
Un órgano para trasplante sale del hospital donante en una nevera con hielo y tiene pocas horas para llegar al receptor; en el caso del corazón, unas cuatro. Mientras dura el viaje nadie sabe con certeza a qué temperatura va, si alguien ha abierto la tapa o si la caja se ha llevado un golpe.
</p>

<p align="justify">
OrganTrack es esa misma nevera con un ESP32 dentro. Mide la temperatura del órgano y la del hielo, la humedad, las aperturas de la tapa y la aceleración, y manda cada lectura por MQTT a un Node-RED en la nube. Allí se lleva la cuenta del tiempo de isquemia, se estima cuánto falta para llegar al hospital con las rutas de OpenStreetMap y se mira qué tiempo hace en la carretera con OpenWeatherMap. Si algo se sale de rango, la caja pita y el LED pasa a rojo.
</p>

## Hardware

<div align="center">

| Elemento | Para qué |
|---|---|
| ESP32 FireBeetle | Controlador de la nevera |
| DHT11 | Temperatura y humedad junto al órgano |
| LM35 | Temperatura del hielo |
| Sensor Hall | Apertura de la tapa |
| MMA8452Q | Golpes y caídas |
| Pulsador | Confirmar la entrega |
| Buzzer y LED RGB | Avisos en la propia caja |
| Lector RFID/NFC | Traspasos de custodia |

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
