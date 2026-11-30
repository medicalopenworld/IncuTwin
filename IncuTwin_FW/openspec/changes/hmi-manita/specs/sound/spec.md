## ADDED Requirements

### Requirement: Melodía de «Coge mi manita» [manual]
Al completarse el gesto (pasa a completado con el bebé a la vista) SHALL sonar una vez E5 140 ·
G5 140 · C6 220 · 0 60 · A5 140 · G5 140 · E5 140 · G5 180 · 0 60 · C6 420 (~1,6 s): alegre y suave,
sin pasar de C6 ni repetir un pitido, nada que recuerde a una alarma. SHALL sonar al volumen de
Ajustes (Apagado: nada) y, como la ha provocado el dedo, también en horario nocturno. Sustituye a lo
que suene, como cualquier melodía.

#### Scenario: Completar el gesto
- **WHEN** con volumen Medio se mantiene el dedo hasta completar «Coge mi manita»
- **THEN** a la vez que el fondo se vuelve coral suave suena la melodía una sola vez

#### Scenario: Volumen apagado
- **WHEN** se completa el gesto con volumen Apagado
- **THEN** no suena nada

## MODIFIED Requirements

### Requirement: Clic táctil [manual]
Cada pulsación sobre un botón (incluidos los de los diálogos, las tarjetas que se pueden tocar y el
icono WiFi) SHALL producir un tic de 25 ms (A6, 1760 Hz) al volumen configurado, una sola vez:
al soltar si la pulsación cuenta como clic (sin haber deslizado) o al cumplirse la pulsación larga
(1 s). Empezar a deslizar una lista con el dedo sobre una tarjeta NO SHALL sonar. La duración del tic
NO SHALL depender de lo que esté pintando la pantalla (el sonido va en su propia tarea, por encima
de la de LVGL). Con volumen Apagado no suena. El tic NO SHALL interrumpir una melodía en curso ni
sustituir a una pedida a la vez, ni sonar al tocar al bebé (que tiene su latido). Un error de
lectura del táctil a mitad de una pulsación NO SHALL contar como soltar.

#### Scenario: Pulsar en ajustes
- **WHEN** se pulsa "English" con volumen Medio
- **THEN** se oye un tic breve al soltar y el idioma cambia

#### Scenario: Deslizar la Tienda
- **WHEN** se apoya el dedo en una tarjeta de la Tienda y se desliza la rejilla
- **THEN** la rejilla se mueve y no suena nada

#### Scenario: Cambiar de pestaña
- **WHEN** se pulsa la casa de la barra desde Ajustes (la pantalla se desliza 220 ms)
- **THEN** el tic dura lo mismo que al pulsar un botón con la pantalla quieta

#### Scenario: Volumen apagado
- **WHEN** se pulsa cualquier botón con volumen Apagado
- **THEN** no suena nada
