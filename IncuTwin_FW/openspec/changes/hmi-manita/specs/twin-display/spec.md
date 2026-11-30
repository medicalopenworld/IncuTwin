## ADDED Requirements

### Requirement: Nombre «Coge mi manita» [manual]
El gesto SHALL llamarse «Coge mi manita» ("Hold my little hand" en inglés) en todo lo que se ve: el
botón de Inicio, la burbuja que sale al tocar al bebé en reposo, la descripción del sello «Primera
mano» y la fila de Manita en «Tu camino». En el botón (84 px útiles) SHALL caber en dos líneas sin
cortarse en los dos idiomas.

#### Scenario: Botón en inglés
- **WHEN** el idioma es inglés y hay bebé
- **THEN** el botón dice "Hold my" / "little hand" en dos líneas, sin «...»

### Requirement: Contador de corazones en Inicio [manual]
Arriba en el centro de Inicio SHALL verse el saldo de corazones (corazón de píxeles y el número en
una etiqueta de juguete), a la altura del botón del país, salvo en la despedida del modo acompañar y
en el final del gesto (completado y agradecimiento). En la demo SHALL enseñar el saldo de la demo.
Tocarlo SHALL abrir Corazones. El nombre del país, a la derecha, SHALL verse solo si cabe entero
entre el contador y el borde; si no, el botón del país lleva solo la bandera (el nombre está en el
mapa).

#### Scenario: Abrir Corazones
- **WHEN** con 23 corazones se toca el contador de Inicio
- **THEN** se abre Corazones con 23 arriba a la derecha y la barra sigue con Inicio activo

#### Scenario: País largo
- **WHEN** el bebé es de Guatemala
- **THEN** el botón del país enseña solo la bandera y no se monta con el contador

## MODIFIED Requirements

### Requirement: Pantalla Corazones [manual]
La barra de navegación SHALL tener cinco botones: Inicio (casa), Notificaciones (sobre, con el punto
de no leídas), Tienda (carrito de píxeles, en el centro), Historial (pollito) y Ajustes (rueda).
Corazones no está en la barra: se abre tocando el contador de corazones de Inicio (o la franja de un
sello, nivel o guirnalda) y su «‹» arriba a la izquierda vuelve a Inicio; mientras se ve, la barra
sigue con Inicio activo. La pantalla Corazones SHALL enseñar, en una lista con scroll: el saldo
grande con el nivel y lo que falta para el siguiente ("18 para Cosquillitas"); la racha (la semana
de lunes a domingo, "N días seguidos" y los abrazos guardados); los siete sellos (tocar uno abre
"qué es y cómo se consigue"); y el pasaporte (todas las banderas, con un corazón dorado si alguno de
sus bebés se fue a casa; vacío: "Dale la mano a un bebé y su país aparecerá aquí"). El saldo SHALL
verse arriba a la derecha aunque se baje por la lista. Inicio NO SHALL tener página de Logros.
Bajo la barra del nivel, si el siguiente nivel es Caricia o Cosquillitas, SHALL decir qué abre
("Caricia abre: acariciarle"); tocar la tarjeta del nivel SHALL abrir «Tu camino».

#### Scenario: Volver a Inicio
- **WHEN** desde Corazones se toca «‹» o la casa de la barra
- **THEN** vuelve Inicio deslizándose hacia la derecha

#### Scenario: Ver un sello que falta
- **WHEN** se toca el sello «Un mes seguido» aún sin conseguir
- **THEN** sale un diálogo «Un mes seguido» con "30 días seguidos dándole la mano"

### Requirement: Pantalla Tienda [manual]
La Tienda SHALL ser la pestaña del centro de la barra (carrito). SHALL tener «Tienda» arriba en el
centro, el saldo arriba a la derecha y las pestañas Gorros, Mantas, Fondos y Efectos, todas visibles
a la vez; desde la barra se entra siempre por la rejilla, arriba del todo. Lo primero de la rejilla,
en todas las pestañas, SHALL ser «Una IncuNest con tu nombre» a todo lo ancho, con su precio o
«Pedida»; tocarla SHALL pedir el canje como antes (en la demo, el aviso de que no se puede). Gorros
SHALL tener un conmutador Niño / Niña. Caben dos filas de tres tarjetas sin que se monten los
textos; cada tarjeta SHALL enseñar su muestra (el bebé con esa ropa puesta en gorros y mantas), su
nombre y su estado: «Elegido», «Usar», el precio con un corazón o «Desde el 24» (Navidad fuera de
temporada). Tocar un gorro, una manta o Papá Noel SHALL abrir Probar: el bebé con eso puesto, «‹»
para volver a la rejilla y un botón «Comprar por N», «Usar», «Elegido», «Desde el 24 de diciembre»
(inactivo) o «Te faltan N corazones» (inactivo). Comprar SHALL preguntar antes de gastar. Al salir
de la Tienda SHALL soltar los bebés de las tarjetas.

#### Scenario: Probar y comprar
- **WHEN** con 23 corazones se toca el gorro Menta de niño y luego «Comprar por 15» y se confirma
- **THEN** el saldo pasa a 8, el botón dice «Elegido» y el bebé de Inicio lleva el gorro Menta

#### Scenario: Navidad antes del 24
- **WHEN** es 10 de diciembre y se toca Papá Noel
- **THEN** se ve el bebé con el gorro de Papá Noel y el botón dice «Desde el 24 de diciembre», inactivo

#### Scenario: El canje especial en la Tienda
- **WHEN** se abre la Tienda desde la barra
- **THEN** lo primero es «Una IncuNest con tu nombre» con su precio, y debajo las tarjetas de Gorros

### Requirement: «?» y bandera en la pantallita [manual]
La barra de arriba de Inicio SHALL tener la marca a la izquierda, el contador de corazones en el
centro y un «?» a la derecha que abre «¿Qué estoy viendo?» con el país de la IncuNest (sin país, el
texto sin él). La bandera del país SHALL ir sola, en un marco tinta pequeño, en la esquina de arriba a
la derecha de la pantallita, sin tapar al bebé ni el halo; tocarla SHALL llevar al mapa. Ni el «?» ni
la bandera se ven en la despedida ni en el final del gesto.

#### Scenario: País largo
- **WHEN** el bebé es de Guatemala
- **THEN** arriba se ven la marca, el contador y el «?», y la bandera de Guatemala en la pantallita

### Requirement: Símbolo de calor cálido [manual]
El símbolo «Recibe calor» SHALL ser el termómetro con ondas de calor de la app (elegido por Pablo el
30-nov-2026), con sus mismas formas y colores (`tools/data/heat_icon_app.json`, copia del diseño de la
app), sobre el fondo de su etiqueta: ámbar suave calentando y verde suave estable. Nunca rojo de alarma
ni llama.

### Requirement: Llama de racha [manual]
Con 3 días seguidos o más, el corazón del contador de Inicio SHALL llevar dentro una llama animada
(fotogramas de `tools/data/streak_flame.json`, los mismos que la app; naranja con núcleo amarillo y
contorno crema, nunca roja): S de 3 a 6 días, M de 7 a 13, L desde 14; sin racha, el corazón solo. SHALL
titilar (4 fotogramas, ~140 ms con orden y tiempos algo irregulares, 300 ms en el horario nocturno) solo
con Inicio a la vista y la pantalla encendida. Al subir la racha SHALL crecer a x1,4 y volver, con «+1
día» que sube y se desvanece; al llegar a 3 SHALL encenderse de una chispa con «¡En racha!». El salto
sale con Inicio en reposo y antes que la celebración de sellos y países. En la racha de Corazones, la llama de píxeles junto a «N días
seguidos». La tarjeta de la racha SHALL explicar «Con 3 días seguidos, ¡todos tus
corazones valen el doble!» y, en racha, «¡En racha! Tus corazones valen el doble». (Borrador: la regla
del doble aún no está en `rewards`; no publicar la frase sin ella.)

### Requirement: Sello o país nuevo [manual]
Al ganar un sello o un país nuevo del pasaporte SHALL salir una celebración de unos 2 s sobre Inicio:
el sello o la bandera salta y se aprieta como un tampón con unas chispas, y los corazones que da (+5
por sello, +10 «Se fue a casa», +3 por país; de momento solo se enseñan) vuelan al contador. NO SHALL
salir a mitad de «Coge mi manita» ni en su agradecimiento (se encola y sale después), ni con la franja
o un diálogo abiertos; si empieza un gesto, se corta. Sin rojo de alarma.

#### Scenario: Sello al terminar el gesto
- **WHEN** el primer «Coge mi manita» del día gana «Una semana»
- **THEN** la celebración sale cuando acaba el agradecimiento, no antes
