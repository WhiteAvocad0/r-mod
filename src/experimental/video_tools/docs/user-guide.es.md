<!-- en: a4e7e8c8 -->

# Herramientas de vídeo: guía del usuario

[English](user-guide.md) · [简体中文](user-guide.zh_CN.md) · **Español** · [Deutsch](user-guide.de.md) · [Français](user-guide.fr.md) | [Presentación del módulo (en inglés)](../README.md)

Forma de onda, parade RGB, vectorscopio, histograma, diagrama CIE, falso color y marcas sobre la imagen en directo de la EOS R5. Los diagramas funcionan también en la reproducción. Todo ello solo se ve en la pantalla trasera y en el visor, nunca en la grabación ni en la salida HDMI.

| Capítulo | Contenido |
| --- | --- |
| [1. Resumen de las herramientas](#1-resumen-de-las-herramientas) | Qué herramienta responde a qué pregunta |
| [2. Activar y desactivar las herramientas](#2-activar-y-desactivar-las-herramientas) | Opción del menú, pantalla trasera y visor, opciones de compilación |
| [2.1 Primeros ajustes](#21-primeros-ajustes) | Del modo de vídeo al primer diagrama |
| [2.2 Pantalla trasera y visor](#22-pantalla-trasera-y-visor) | En qué se diferencian ambas pantallas |
| [2.3 Opciones de compilación](#23-opciones-de-compilación) | Qué opción necesita cada herramienta |
| [3. Forma de onda](#3-forma-de-onda) | El brillo a lo ancho del encuadre |
| [3.1 Qué se mide](#31-qué-se-mide) | Señal, puntos, resolución |
| [3.2 Escala y niveles de referencia](#32-escala-y-niveles-de-referencia) | Tarjeta gris, un paso por encima y recorte para cada curva |
| [3.3 Leer la exposición](#33-leer-la-exposición) | Subexpuesta, medida y sobreexpuesta |
| [3.4 Leer Canon Log](#34-leer-canon-log) | Tarjeta gris, negro y margen en Canon Log 3 |
| [3.5 Select Line](#35-select-line) | La forma de onda de una sola línea de la imagen |
| [3.6 Escala en nits para HDR PQ](#36-escala-en-nits-para-hdr-pq) | Luminancia en una pantalla HDR en cd/m² |
| [3.7 Niveles de la cebra en la forma de onda](#37-niveles-de-la-cebra-en-la-forma-de-onda) | El margen antes de que aparezcan las rayas |
| [4. Parade RGB e YPbPr](#4-parade-rgb-e-ypbpr) | Balance de blancos y recorte en cada canal |
| [5. Vectorscopio](#5-vectorscopio) | Tono, saturación, recuadros del 75 %, línea de tono de piel |
| [6. Histograma](#6-histograma) | Distribución de los niveles, luminosidad o RGB |
| [7. Diagrama CIE](#7-diagrama-cie) | Colores fuera de Rec. 709 y BT.2020 |
| [8. Falso color](#8-falso-color) | Los seis colores, sus niveles y sus pantallas |
| [9. Spot](#9-spot) | Medir una parte de la imagen |
| [10. Marcas](#10-marcas) | Líneas, marcos y máscaras para componer |
| [10.1 Líneas para componer](#101-líneas-para-componer) | Centro, horizonte, tercios |
| [10.2 Relaciones de aspecto y máscaras](#102-relaciones-de-aspecto-y-máscaras) | Qué conserva otro formato de la imagen |
| [10.3 Área segura](#103-área-segura) | Sitio para títulos y logotipos |
| [10.4 Marcos propios](#104-marcos-propios) | Varios formatos a la vez, cualquier tamaño y posición |
| [11. Ajustes de los diagramas](#11-ajustes-de-los-diagramas) | El aspecto de un diagrama y qué ajuste actúa sobre cuál |
| [11.1 Tamaño y posición](#111-tamaño-y-posición) | Puntos y parte de la imagen en cada pantalla |
| [11.2 Opacidad](#112-opacidad) | Cuánto queda visible de la imagen |
| [11.3 Gain e Y Position de la forma de onda](#113-gain-e-y-position-de-la-forma-de-onda) | Un rango menor, medido en pasos más finos |
| [11.4 Gain del vectorscopio](#114-gain-del-vectorscopio) | Un centro mayor, no medido en pasos más finos |
| [11.5 Attack y Persistence](#115-attack-y-persistence) | Altas luces pequeñas, parpadeo y picos |
| [11.6 Scale](#116-scale) | Activar y desactivar líneas y números |
| [12. Diagramas en la reproducción](#12-diagramas-en-la-reproducción) | Comprobar fotos y clips en la localización |
| [13. Procedimientos de trabajo](#13-procedimientos-de-trabajo) | Paso a paso para tareas habituales |
| [13.1 Exponer Canon Log y Canon Log 3](#131-exponer-canon-log-y-canon-log-3) | Tarjeta gris, altas luces, diferencia |
| [13.2 Exponer HDR PQ](#132-exponer-hdr-pq) | Tarjeta gris y recorte |
| [13.3 Relación entre luz principal y relleno](#133-relación-entre-luz-principal-y-relleno) | Dos lecturas con el spot |
| [13.4 Balance de blancos con parade y vectorscopio](#134-balance-de-blancos-con-parade-y-vectorscopio) | Tarjeta neutra en dos diagramas |
| [13.5 Igualar cámaras](#135-igualar-cámaras) | Primero el nivel, después el color |
| [13.6 Uniformidad de una pantalla verde](#136-uniformidad-de-una-pantalla-verde) | Caída de luz a lo ancho y de arriba abajo |
| [13.7 Recorte en un canal](#137-recorte-en-un-canal) | Luz y ropa saturadas |
| [13.8 Encuadrar para varios formatos a la vez](#138-encuadrar-para-varios-formatos-a-la-vez) | 16:9, 4:5 y 9:16 en un solo plano |
| [13.9 Luz saturada para una entrega en Rec. 709](#139-luz-saturada-para-una-entrega-en-rec-709) | Encontrar los colores que una entrega no puede contener |
| [14. Páginas del menú](#14-páginas-del-menú) | Todas las filas y sus valores |
| [14.1 Assistance Functions](#141-assistance-functions) | Pantallas, opacidad, tipo de diagrama |
| [14.2 Waveform Settings](#142-waveform-settings) | Tamaño, tipo, ganancia, línea |
| [14.3 Vectorscope Settings](#143-vectorscope-settings) | Tipo, ganancia, escala |
| [14.4 Extended Settings](#144-extended-settings) | Niveles de la cebra, histograma, páginas de falso color y marcas, restablecer |
| [14.5 Trace and Lines](#145-trace-and-lines) | Attack y Persistence |
| [14.6 Button and Touch](#146-button-and-touch) | Botón de la fila rápida, aviso, toque en el diagrama |
| [14.7 False Color](#147-false-color) | Pantallas, niveles, leyenda |
| [14.8 Markers](#148-markers) | Pantallas, marca central, líneas |
| [14.9 Frames and Masks](#149-frames-and-masks) | Relación de aspecto, máscara, área segura |
| [14.10 User Markers](#1410-user-markers) | Tamaño y posición de marcos propios |
| [14.11 Números](#1411-números) | Introducir una línea, un tamaño o una relación |
| [15. Fila rápida](#15-fila-rápida) | Botones sobre la imagen en directo |
| [15.1 Pantalla trasera](#151-pantalla-trasera) | Los botones y su efecto |
| [15.2 Fila de Select Line](#152-fila-de-select-line) | Mover la línea sobre la imagen en directo |
| [15.3 Mover un diagrama](#153-mover-un-diagrama) | Arrastrar con el dedo |
| [15.4 Tocar un diagrama](#154-tocar-un-diagrama) | Cambiar el tamaño con el dedo |
| [15.5 Visor](#155-visor) | Los controles, la elección del botón, el aviso |
| [15.6 Panel durante la grabación](#156-panel-durante-la-grabación) | Todos los ajustes durante un clip |
| [16. Límites](#16-límites) | Qué no está disponible y qué resolución tiene la medición |
| [16.1 Cuándo no está disponible una herramienta](#161-cuándo-no-está-disponible-una-herramienta) | Modos de vídeo y situaciones |
| [16.2 Forma de onda: medida por hardware, no por el procesador](#162-forma-de-onda-medida-por-hardware-no-por-el-procesador) | Valores, pasos y carga de ambos métodos |
| [16.3 Vectorscopio: medido por hardware, no por el procesador](#163-vectorscopio-medido-por-hardware-no-por-el-procesador) | La misma comparación para el color |
| [16.4 Histograma, diagrama CIE y reproducción: contados por el procesador](#164-histograma-diagrama-cie-y-reproducción-contados-por-el-procesador) | Qué se cuenta y con qué frecuencia |
| [16.5 8K MP4 y 4K a 100p y 120p](#165-8k-mp4-y-4k-a-100p-y-120p) | Qué cambia en estos modos |
| [17. Solución de problemas](#17-solución-de-problemas) | Observaciones y sus causas |
| [17.1 No hay diagrama](#171-no-hay-diagrama) | Qué comprobar, en orden |
| [17.2 El diagrama desaparece durante la grabación](#172-el-diagrama-desaparece-durante-la-grabación) | Búfer o calor |
| [17.3 Lecturas inesperadas](#173-lecturas-inesperadas) | Escala, negro, blanco, trazo débil |
| [17.4 No hay falso color, o los colores están en un nivel equivocado](#174-no-hay-falso-color-o-los-colores-están-en-un-nivel-equivocado) | Cebra, pantallas, niveles |
| [17.5 Filas grises y opciones que faltan](#175-filas-grises-y-opciones-que-faltan) | Motivos en la pantalla |
| [17.6 Los ajustes no se conservaron](#176-los-ajustes-no-se-conservaron) | Cuándo se escriben |
| [17.7 SET o el botón de ampliación reacciona más tarde](#177-set-o-el-botón-de-ampliación-reacciona-más-tarde) | El botón de la fila rápida |

![Imagen en directo con una forma de onda, líneas de encuadre y el botón de la fila rápida](images/overview.jpg)

**Figura 1.** Imagen en directo con **1** una forma de onda, **2** líneas de encuadre, **3** el botón de la fila rápida.[^scenes]

Las ilustraciones del menú de esta guía son esquemáticas. Los nombres que aparecen en la cámara están en inglés; su significado figura entre paréntesis la primera vez.

Las herramientas necesitan el firmware `1.8.1` o posterior. Hasta ahora solo se ha usado `2.2.1` en una cámara. Una prueba automática en una cámara también ha mostrado el histograma, el diagrama CIE, los diagramas en la reproducción sobre la imagen inicial de un clip y los de 8K MP4 y 4K a 120p. Probados solo en un PC, todavía no en una cámara: los diagramas sobre fotos y clips en pausa, la escala en nits, los niveles de la cebra en la forma de onda, las páginas del menú del falso color y de las marcas, el toque en un diagrama, la elección del botón con su aviso, el panel durante la grabación y los diagramas en 4K a 100p. Una compilación tiene las herramientas [elegidas al prepararla](#23-opciones-de-compilación). Cómo preparar una compilación con estas herramientas, y cuáles se han probado en una cámara, se describe en las [instrucciones detalladas (en inglés)](../../../../docs/usage.md#extras-without-xpan---profile-extras).

<!-- en: 3a0d3280 -->

## 1. Resumen de las herramientas

| Pregunta | Herramienta |
| --- | --- |
| ¿Dónde están las altas luces y las sombras, y en qué parte del encuadre? | [Forma de onda](#3-forma-de-onda) |
| ¿Se recorta un canal? ¿Es neutro el blanco? | [Parade RGB](#4-parade-rgb-e-ypbpr) |
| Tono y saturación, tonos de piel, igualar cámaras | [Vectorscopio](#5-vectorscopio) |
| ¿Cómo se reparten los niveles en todo el encuadre? | [Histograma](#6-histograma) |
| ¿Qué colores quedan fuera de Rec. 709? | [Diagrama CIE](#7-diagrama-cie) |
| ¿Están la tarjeta gris, la piel y el recorte en el nivel previsto, vistos en la propia imagen? | [Falso color](#8-falso-color) |
| ¿Qué nivel tiene esta cara, tarjeta o pared? | [Spot](#9-spot) |
| ¿Cuántos nits tendrá esta parte en una pantalla HDR? | [Escala en nits](#36-escala-en-nits-para-hdr-pq) |
| ¿Cuánto margen queda antes de que aparezca la cebra? | [Niveles de la cebra en la forma de onda](#37-niveles-de-la-cebra-en-la-forma-de-onda) |
| ¿Está iluminado el fondo de manera uniforme? | [Forma de onda con ganancia](#136-uniformidad-de-una-pantalla-verde) |
| ¿Qué queda en 2.39:1 o 9:16, y dentro del área segura? | [Marcas](#10-marcas) |
| ¿Está bien expuesta la última toma? | [Diagramas en la reproducción](#12-diagramas-en-la-reproducción) |

Se muestra un solo diagrama a la vez. El falso color y las marcas pueden estar activos al mismo tiempo.

<!-- en: 2ef53d00 -->

## 2. Activar y desactivar las herramientas

### 2.1 Primeros ajustes

1. Ponga la cámara en modo de vídeo. Los diagramas y el falso color solo funcionan en ese modo.
2. En el menú de configuración de Canon, abra `Assistance Functions` (funciones de asistencia). Es la opción que Canon llama **Battery info.** (información de la batería).
3. `WFM: LCD` activa el diagrama en la pantalla trasera y `WFM: VF`, en el visor. En el primer arranque está activo en la pantalla trasera y desactivado en el visor.
4. `WFM Function` (función del diagrama) selecciona el diagrama: `Waveform Monitor` (forma de onda), `Vectorscope` (vectorscopio), `Histogram` (histograma) o `CIE Diagram` (diagrama CIE).

En estos nombres, "WFM" designa el diagrama, sea cual sea el seleccionado. Los cambios se ven al cerrar el menú. Todos los ajustes se conservan al apagar la cámara.

El falso color se activa con la opción Zebra (cebra) del propio menú de Canon, véase [Falso color](#8-falso-color). Las marcas se activan en [su propia página](#148-markers).

### 2.2 Pantalla trasera y visor

Ambos muestran el mismo diagrama con los mismos ajustes. Se diferencian en estos puntos:

| | Pantalla trasera | Visor |
| --- | --- | --- |
| Puntos de la pantalla | 1024 x 682 | 1600 x 1200 |
| Puntos de la imagen en directo en ella | 1024 x 576 | 1408 x 792 |
| Diagrama en el primer arranque | Activado | Desactivado |
| Se activa con | `WFM: LCD` | `WFM: VF` |
| Parte de la imagen que cubre un diagrama | [Mayor](#111-tamaño-y-posición) | [Menor](#111-tamaño-y-posición) |
| Posición del diagrama | Derecha, izquierda o [movido con el dedo](#153-mover-un-diagrama). `Fullscreen`: en el centro | Derecha o izquierda. `Fullscreen`: en el centro |
| Botón INFO de Canon | La página sin indicaciones oculta el diagrama y la fila rápida | No oculta el diagrama |
| Fila rápida | Se abre con un botón de la pantalla o con un [botón de la cámara](#155-visor) y se maneja con el dedo | Se abre con un [botón de la cámara](#155-visor) y se maneja con el dial, el joystick y SET |
| Tocar el diagrama | Puede [cambiar su tamaño](#154-tocar-un-diagrama) | Sin efecto |
| Falso color, marcas | Se eligen en `Show on` (mostrar en) de sus páginas del menú | Se eligen en `Show on` de sus páginas del menú |

El marco del [spot](#9-spot), la línea de [Select Line](#35-select-line) y las [marcas](#10-marcas) señalan la misma parte de la escena en ambos. El marco y la línea aparecen en la pantalla que muestra el diagrama.

### 2.3 Opciones de compilación

| Herramienta | Opción de compilación | Necesita también |
| --- | --- | --- |
| Forma de onda, parade RGB, vectorscopio | `--scopes` | |
| [Páginas del menú](#14-páginas-del-menú) con todos los ajustes, YPbPr, spot, Select Line, escala en nits, niveles de la cebra | `--video-menu` | `--scopes` |
| [Fila rápida](#15-fila-rápida), mover y tocar un diagrama, panel durante la grabación | `--quick-row` | `--video-menu` |
| [Histograma](#6-histograma) | `--histogram` | `--video-menu` |
| [Diagrama CIE](#7-diagrama-cie) | `--cie-diagram` | `--video-menu` |
| [Diagramas en la reproducción](#12-diagramas-en-la-reproducción) | `--playback-scopes` | `--video-menu` |
| [Diagramas en 8K MP4 y en 4K a 100p y 120p](#165-8k-mp4-y-4k-a-100p-y-120p) | `--scopes-fast-modes` | `--video-menu` |
| [Falso color](#8-falso-color) | `--false-color` | |
| Leyenda de los colores | `--false-color-key` | `--false-color` |
| [Marcas](#10-marcas) | `--marker-lines` o `--marker-frame` | |

Como las demás herramientas, `--scopes-fast-modes` se puede compilar para el firmware `1.8.1` o posterior. En una cámara ha funcionado con `2.2.1`; para las versiones anteriores está preparada, pero todavía no ha funcionado en una cámara.

Las filas del menú y los botones de una herramienta que no está en la compilación no aparecen. El falso color y las marcas funcionan también sin las páginas del menú, pero entonces mantienen las pantallas y las líneas elegidas al compilar. Esta guía describe una compilación con todas las opciones. Los comandos están en las [instrucciones detalladas (en inglés)](../../../../docs/usage.md#extras-without-xpan---profile-extras).

<!-- en: 70b4682f -->

## 3. Forma de onda

![Un encuadre y debajo su forma de onda, con cuatro zonas marcadas](images/waveform.jpg)

**Figura 2.** Un encuadre y su forma de onda. Cada punto de abajo indica el nivel del punto de arriba: **A** tarjeta gris al 40 %, **B** frente al 62 %, **C** fuente de luz en cuadro que se recorta al 100 %, **D** fondo oscuro al 4 %.[^scenes]

### 3.1 Qué se mide

- **Señal:** la imagen en directo tal como la cámara la prepara para sus pantallas, en 10 bits, con la curva de la imagen aplicada: el estilo de imagen, Canon Log, Canon Log 3 o HDR PQ. No se lee el archivo grabado.
- **Cuentan todos los puntos.** La unidad de forma de onda de la cámara cuenta los 2048 x 1080 puntos de la imagen en directo, o 4096 x 2160 cuando tiene ese tamaño. En 8K MP4 y en 4K a 100p y 120p es una [copia pequeña con menos columnas](#165-8k-mp4-y-4k-a-100p-y-120p).
- **Eje horizontal:** la posición en el encuadre, de izquierda a derecha, en 512 columnas.
- **Eje vertical:** la luma (Y') en 128 líneas. Una línea son 8 códigos de 10 bits, es decir, un 0,8 %.
- **Intensidad del trazo:** el número de puntos con ese nivel en esa columna.

### 3.2 Escala y niveles de referencia

Las líneas están en 0, 25, 50, 75 y 100 %. En una imagen normal y en HDR PQ corresponden a los códigos 0 a 1023. En Canon Log y Canon Log 3 corresponden a los códigos 64 a 940, por lo que el trazo puede bajar del 0 % y llegar al 109 %. En HDR PQ, las líneas pueden indicar [niveles en nits](#36-escala-en-nits-para-hdr-pq) en su lugar.

| Imagen | Tarjeta gris (18 %) | Un paso por encima | Recorte |
| --- | --- | --- | --- |
| Estilo de imagen | 40 % | 58 % | 100 % |
| Canon Log | 33 % | 45 % | hasta 109 % |
| Canon Log 3 | 33 % | 43 % | de 71 a 109 %, según la sensibilidad ISO |
| HDR PQ | 38 % | 46 % | alrededor de 72 % |

- **Canon Log, Canon Log 3:** según las curvas publicadas por Canon.
- **HDR PQ:** 38 % y 46 % son las referencias de exposición de estas herramientas, unos 26 y 61 cd/m² según SMPTE ST 2084. La norma no dice dónde sitúa una cámara la tarjeta gris. El nivel habitual de recorte es de alrededor del 72 %; compruébelo con sus ajustes.
- **Estilo de imagen:** Canon no publica la curva. Son valores de referencia, no verificados con una tarjeta gris.

### 3.3 Leer la exposición

![La misma escena dos pasos por debajo, con la exposición medida y dos pasos por encima](images/waveform-exposure.jpg)

**Figura 3.** La misma escena: **A** dos pasos por debajo, **B** con la exposición medida, **C** dos pasos por encima.[^scenes]

- **A:** La tarjeta baja del 40 a alrededor del 17 %. El fondo está sobre la línea del 0 %: se pierde el detalle en las sombras.
- **B:** La tarjeta está al 40 % y el lado de la cara iluminado por la luz principal llega a alrededor del 75 %. Solo se recorta la fuente de luz en cuadro.
- **C:** La señal de la frente queda recortada al 100 %, con un borde superior plano.

Un borde superior plano es indicio de recorte, pero una superficie iluminada de manera uniforme se ve igual. Para comprobar una alta luz, baje ligeramente la exposición. Si aparece textura donde el trazo era plano, estaba recortada.

### 3.4 Leer Canon Log

![La misma exposición como imagen normal y en Canon Log 3](images/waveform-log.jpg)

**Figura 4.** La misma exposición: **A** imagen normal, **B** Canon Log 3.[^scenes]

En Log la tarjeta está al 33 % en lugar del 40 %. El negro sube a alrededor del 7 %. La fuente de luz en cuadro, recortada en A, está a alrededor del 75 %, con margen disponible en las altas luces.

Con sensibilidades ISO bajas, Canon Log 3 se recorta muy por debajo del 100 %. Juzgue el recorte por la forma del borde superior, no por la línea del 100 %.

### 3.5 Select Line

![Dos líneas de la imagen, a través de la frente y de la tarjeta gris, y la forma de onda de cada una](images/select-line.jpg)

**Figura 5.** La forma de onda de una línea: **A** línea 374, a través de la frente, **B** línea 880, a través de la tarjeta, la camiseta y el cuello.[^scenes]

Con el tipo `Select Line` (seleccionar línea), la forma de onda muestra una sola línea de la imagen. Una línea naranja la señala en la imagen en directo. En A, el nivel baja del lado de la luz principal al de relleno.

- Sirve para seguir el nivel a lo largo de una cara o de una pared, sin el resto del encuadre.
- Las líneas se numeran desde arriba: de 0 a 1079 en Full HD, de 0 a 719 en HD. En 4K y 8K solo se pueden elegir números pares, hasta 2158 y 4318 respectivamente. Al principio es la línea central.
- [Introduzca el número](#1411-números) en la fila `Select Line` de la página `Waveform Settings` (ajustes de la forma de onda), o [mueva la línea](#152-fila-de-select-line) con la fila rápida mientras ve la imagen. Si cambia el tamaño del vídeo, la línea se queda a la misma altura del encuadre y cambia su número.
- Una línea aporta pocos puntos a cada columna, por lo que el trazo es débil. `Attack` (realce) en `High` (alto) o `Max` (máximo) facilita la lectura. La figura 5 usa `Max`.

### 3.6 Escala en nits para HDR PQ

![La misma imagen en HDR PQ con una escala en porcentaje y en nits](images/hdr-nits.jpg)

**Figura 6.** La misma imagen en HDR PQ: **A** escala en porcentaje, **B** en nits. El trazo es el mismo.[^scenes]

HDR PQ guarda luminancias absolutas. Por eso la escala puede indicar para cuántos nits (cd/m²) en una pantalla HDR se graba una parte de la imagen: si la cara se mantiene cerca del nivel previsto y cuánto supera una lámpara los 100 nits. Una pantalla que no alcanza un nivel lo comprime. Ponga `Vertical Scale for HDR` (escala vertical para HDR) en `PQ/HLG` en la página `Waveform Settings`. Con `IRE` la escala está en porcentaje.

| `Gain` | Líneas, en nits |
| --- | --- |
| `1x` | 0, 10, 100, 1000, 10000 |
| `2x` | 1, 5, 20, 100, 400, 1000, 4000 |
| `4x` | 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000 |

Con `2x` y `4x` el diagrama muestra las líneas que están dentro del rango de `Y Position`. Algunos niveles en ambas escalas:

| Nivel | Porcentaje | Nits |
| --- | --- | --- |
| Tarjeta gris, la referencia de estas herramientas | 38 % | 26 |
| Un paso por encima | 46 % | 61 |
| Blanco difuso según UIT-R BT.2408 | 58 % | 203 |
| Recorte habitual | alrededor de 72 % | alrededor de 700 |

- Las líneas siguen SMPTE ST 2084, donde la señal máxima equivale a 10.000 nits. Son exactas para el gris y aproximadas para colores saturados. Todavía no se han comparado con una luminancia conocida en una cámara.
- El ajuste solo actúa en HDR PQ. Cualquier otra imagen conserva la escala en porcentaje. HLG no tiene escala propia, aunque el nombre del valor lo mencione.
- Con `YPbPr`, solo la luminosidad tiene estas líneas.

### 3.7 Niveles de la cebra en la forma de onda

![Una forma de onda con dos líneas continuas llamadas Z1 y Z2](images/zebra-lines.jpg)

**Figura 7.** Los niveles de la cebra como líneas continuas: `Z1` en 60 %, `Z2` en 95 %.[^scenes]

Zebra 1 marca un intervalo alrededor de su nivel, Zebra 2 todo lo que supera el suyo. La forma de onda muestra cuánta parte de la imagen está cerca. Ponga `Waveform Lines` (líneas de la forma de onda) en `Zebra` en la página `Extended Settings`. La forma de onda tiene entonces una línea continua en cada nivel de cebra dentro del rango mostrado, llamada `Z1` o `Z2`, y se ve cuánto margen queda antes de que aparezcan las rayas.

- **Niveles:** los del ajuste de cebra de Canon, para el patrón elegido allí. Las líneas siguen los cambios hechos en el menú de Canon.
- **Cebra activada o no:** las líneas están en ambos casos. `Scale` no las cambia.
- **Parade:** con `RGB` las líneas atraviesan los tres canales; con `YPbPr`, solo la luminosidad.
- La primera vez, compare las líneas con las rayas. Todavía no se ha comprobado en una cámara.

<!-- en: 317c4ce8 -->

## 4. Parade RGB e YPbPr

Seleccione `RGB` o `YPbPr` en la fila `Type` (tipo) de la página `Waveform Settings`.

![Una pared neutra con balance de blancos correcto, cálido y frío](images/parade-cast.jpg)

**Figura 8.** Una pared neutra con tres balances de blancos: **A** correcto, **B** demasiado cálido, **C** demasiado frío.[^drawings]

En A, los tres canales tienen la misma altura. En B, el rojo está por encima del verde y el azul por debajo; en C, al revés. La pendiente en los tres es la caída de la luz de izquierda a derecha.

- **RGB** muestra R', G' y B' uno al lado del otro, cada uno con todo el ancho del encuadre en 128 columnas y con la escala de la forma de onda.
- El recorte en un canal se ve aquí antes que en la forma de onda: un rojo o un azul saturados aportan poco al brillo.
- En Canon Log, Canon Log 3 y HDR PQ, el parade se calcula con coeficientes BT.709, mientras que la señal es BT.2020. Las zonas neutras se leen correctamente. Tome los colores saturados solo como aviso y compruebe los críticos en la grabación.
- **YPbPr** muestra la luma y después las señales de diferencia de color azul (Pb) y roja (Pr). En estas dos, el 50 % significa sin color.

<!-- en: 2aa3b294 -->

## 5. Vectorscopio

![Barras de color al 75 % y su vectorscopio](images/vectorscope-boxes.jpg)

**Figura 9.** Barras de color al 75 % y su vectorscopio.[^drawings]

- La **dirección** es el tono y la **distancia al centro**, la saturación. El eje horizontal es Cb y el vertical, Cr. Blanco, gris y negro están en el centro.
- **Resolución:** 256 x 256 celdas de 4 códigos de 10 bits, alrededor del 0,4 % del rango completo de Cb o Cr. La imagen en directo tiene un valor de color para dos puntos contiguos, así que se cuentan 1.105.920 valores con 2048 x 1080.
- **Recuadros:** los objetivos para los colores de unas barras de color al 75 %: `R`, `Mg`, `B`, `Cy`, `G`, `Yl`. Están calculados para BT.709 en una imagen normal y para BT.2020 en Canon Log, Canon Log 3 y HDR PQ.
- **Línea de tono de piel:** 33 grados a la izquierda del semieje vertical superior, entre `R` y `Yl`, igual en todos los tipos de imagen. Es una referencia para el tono. La piel no tiene que caer exactamente sobre ella.

![Vectorscopio con ganancia 4x: pared neutra, pared cálida, tres tonos de piel](images/vectorscope-use.jpg)

**Figura 10.** Vectorscopio con `Gain` (ganancia) `4x`: **A** pared neutra, **B** la misma pared con un balance de blancos cálido, **C** tres personas de piel clara, media y oscura.[^scenes]

En A, el trazo está en el centro; en B, se ha desplazado hacia el naranja. En C, los trazos de los tres tonos de piel siguen la misma línea y se diferencian en la saturación. La ropa y el fondo grises se quedan en el centro.

`Gain` amplía el centro del diagrama para los colores poco saturados, sin una medición más fina, véase [11.4](#114-gain-del-vectorscopio). El brillo no forma parte del diagrama: un gris oscuro y uno claro están en el mismo sitio.

<!-- en: 2ff80fb9 -->

## 6. Histograma

![La imagen del capítulo 3 y su histograma, para la luminosidad y para rojo, verde y azul](images/histogram.jpg)

**Figura 11.** La imagen de la figura 2 y su histograma: **A** luminosidad, **B** rojo, verde y azul.[^scenes]

El histograma muestra cuántos puntos de la imagen tienen cada nivel, de oscuro a la izquierda a claro a la derecha. No dice en qué parte de la imagen están. Úselo para ver de un vistazo la distribución: una columna alta en el borde izquierdo puede indicar sombras perdidas; en el borde derecho, altas luces recortadas. En comparación con el histograma de Canon, es más grande, se puede mover y tiene los mismos ajustes en la pantalla trasera y en el visor.

- **Selección:** con `Histogram` en la fila `WFM Function` o en la [fila rápida](#151-pantalla-trasera).
- **Luminosidad o colores:** según el tipo de histograma elegido en el menú de Canon. En RGB, rojo, verde y azul están uno al lado del otro, cada uno de oscuro a claro.
- **Eje horizontal:** la señal de 0 a 100 % de su rango completo, en 256 columnas para la luminosidad y 128 para cada color. Las líneas verticales están en cada cuarto; en RGB separan los canales. Por eso el negro de Canon Log y Canon Log 3 no está en el borde izquierdo.
- **Altura:** una columna llega arriba cuando un nivel tiene 1/32 de todos los puntos, alrededor del 3 %. Por eso una pared lisa queda cortada arriba, y las partes pequeñas siguen siendo visibles.
- **Actualización:** unos 12 diagramas por segundo. Se dibuja con los valores que Canon cuenta para su propio histograma, aunque este esté desactivado.

Para el nivel de una tarjeta gris o de una cara, use la [forma de onda](#3-forma-de-onda) o el [spot](#9-spot).

<!-- en: ecfd91f2 -->

## 7. Diagrama CIE

![Tres tonos de piel y una carta de colores saturados, cada uno con su diagrama CIE](images/cie.jpg)

**Figura 12.** Diagrama CIE: **A** tres personas en una imagen normal, **B** una carta de colores saturados en Canon Log 3, cuyos colores exteriores quedan fuera del triángulo de BT.709.[^scenes]

El diagrama CIE 1931 muestra qué colores contiene la imagen, sin importar su luminosidad. La herradura reúne todos los colores que percibe el ojo. Los dos triángulos son BT.709, el espacio de color de las pantallas habituales, y BT.2020, más grande, para HDR. Cada punto luminoso es un color de la imagen. Si está fuera de un triángulo, ese color no se puede mostrar allí sin cambios.

Es útil con luz y telas saturadas: paredes LED, neón, luz de escenario, flores. En Canon Log, Canon Log 3 y HDR PQ muestra antes de la toma qué colores necesitarán compresión de gama o una corrección para una entrega en Rec. 709. Una imagen normal se graba en BT.709, así que sus colores nunca quedan fuera del triángulo pequeño.

1. Encuadre y mantenga la cámara quieta.
2. Seleccione `CIE Diagram` en la fila `WFM Function` o pulse `CIE` en la [fila rápida](#151-pantalla-trasera).
3. El botón muestra un momento `Measuring` (midiendo) y después aparece el diagrama. Es una sola medición: no sigue la imagen.
4. Mientras se ve el diagrama, el mismo botón muestra `Measure again` (medir de nuevo): púlselo para una nueva medición. El diagrama anterior se queda hasta que el nuevo esté completo; una pulsación antes de eso no cambia nada. Sin la fila rápida, abra y cierre la página del menú.

- También mide de nuevo al cambiar el modo de vídeo o la gamma, o al alternar entre la pantalla trasera y el visor.
- Primero se deshace por cálculo la curva de Canon Log, Canon Log 3 o HDR PQ, así que el diagrama muestra los colores tal como están codificados para la grabación. En HLG no hay diagrama y el botón sigue mostrando `CIE`.
- Los puntos casi negros se omiten, porque su color es ruido.
- `Scale` en la página `Vectorscope Settings` activa y desactiva la herradura y los triángulos.
- En una cámara, en Full HD y en 8K MP4, una medición tardó unos 0,6 segundos en espera y 1 segundo durante la grabación. En 4K a 120p no terminó ninguna en la prueba.

<!-- en: 7126fbd0 -->

## 8. Falso color

![La imagen del capítulo 3 en falso color, con la leyenda arriba a la izquierda](images/false-color.jpg)

**Figura 13.** La imagen de la figura 2 en falso color, con la leyenda arriba a la izquierda.[^scenes]

El falso color sustituye seis intervalos de brillo de la imagen en directo por seis colores fijos. Los demás niveles se quedan como están.

| Color | Leyenda | Significado | Estilo de imagen | Canon Log | Canon Log 3 | HDR PQ |
| --- | --- | --- | --- | --- | --- | --- |
| Morado | `Black` | Detalle en las sombras perdido o en riesgo | menos de 3 % | menos de 8 % | menos de 8 % | menos de 1 % |
| Azul | `Low` | Justo por encima del negro | en 3 % | de 8 a 9 % | de 7 a 9 % | de 1 a 2 % |
| Verde | `18%` | Tarjeta gris | de 38 a 42 % | de 32 a 34 % | de 32 a 34 % | de 37 a 39 % |
| Rosa | `+1` | Un paso por encima de la tarjeta, piel clara | de 56 a 59 % | de 43 a 46 % | de 42 a 44 % | de 45 a 47 % |
| Amarillo | `High` | Justo por debajo del recorte | de 95 a 98 % | de 104 a 107 % | por debajo del rojo | de 67 a 70 % |
| Rojo | `Clip` | Detalle en las altas luces perdido o en riesgo | desde 98 % | desde 107 % | desde un nivel entre 69 y 107 %, según el ISO | desde 70 % |

El rojo empieza justo por debajo del nivel de recorte, así que es un aviso, no una prueba. Los límites altos de Canon Log, Canon Log 3 y HDR PQ siguen el nivel de recorte que comunica la cámara; la tabla muestra los valores habituales. En Canon Log 3 dependen de la sensibilidad ISO. Los límites para los estilos de imagen son valores de referencia, no verificados con una tarjeta gris.

- **Activar y desactivar:** la opción Zebra del menú de Canon debe estar activada. El patrón de cebra se superpone a los colores. Para que tape lo menos posible, active solo Zebra 2 al 100 %.
- **Pantallas:** `Show on` en la página [`False Color`](#147-false-color) selecciona la pantalla trasera, el visor, ambos o ninguno.
- **Leyenda:** la fila `Color Key` (leyenda de los colores) muestra u oculta la leyenda pequeña.

![Una imagen en Canon Log 3 con los niveles de Canon Log 3 y con los de una imagen normal](images/false-color-levels.jpg)

**Figura 14.** Una imagen en Canon Log 3: **A** `Levels` en `Auto` o `Canon Log 3`, **B** en `Standard`. En B la tarjeta gris ya no es verde.[^scenes]

**Niveles:** `Auto` usa los niveles de la imagen que se ve en la pantalla y es lo adecuado para casi cualquier vídeo. `Standard`, `Canon Log 3` y `HDR PQ` usan siempre los niveles de ese tipo de imagen. Sirve cuando la pantalla muestra una imagen distinta de aquella para la que se ajusta la exposición, por ejemplo con la asistencia de visualización (View Assist), o para comparar dos cámaras. Si no corresponde a la imagen, los colores no significan lo que dice la tabla. HLG no tiene niveles propios: `Auto` usa allí los de `Standard`, que no son adecuados.

<!-- en: 03d51983 -->

## 9. Spot

![Un cuadrado sobre la cara; su parte de la forma de onda es roja](images/spot.jpg)

**Figura 15.** El spot sobre una cara. En rojo, el trazo de esa zona en la forma de onda.[^scenes]

El spot (medición por zona) mide un cuadrado en el centro del encuadre, 216 x 216 de los 2048 x 1080 puntos. Un marco naranja lo señala en la imagen en directo. El diagrama muestra en rojo el trazo de esa zona, sobre el de todo el encuadre.

- Seleccione `Line+Spot` (forma de onda con medición por zona) en `Type` de la forma de onda, o `Spot` en el del vectorscopio.
- El trazo rojo contiene todos los niveles del cuadrado. Para una lectura, llene el marco naranja con la tarjeta o con una zona uniforme de piel, evite reflejos y lea la parte densa del trazo, no su punto más alto.
- En el vectorscopio, lea la dirección del trazo rojo y su distancia al centro.
- El cuadrado tiene un solo sitio y un solo tamaño. Apunte la cámara al motivo, lea y vuelva a encuadrar.
- Mientras el spot está activo, la escala tiene el color del trazo. `Persistence` (persistencia) no actúa sobre el trazo rojo.

<!-- en: 7d3f146e -->

## 10. Marcas

![Cruz, tercios, 2.39:1 y 9:16](images/framing-lines.jpg)

**Figura 16.** **A** cruz en el centro, **B** tercios, **C** 2.39:1, **D** 9:16.[^scenes]

Las marcas son líneas, marcos y máscaras para componer la imagen. Se refieren a la parte de la imagen que se graba, funcionan también para fotos y nunca aparecen en la foto ni en el vídeo. Las [elegidas al compilar (en inglés)](../../../../docs/usage.md#framing-lines-over-the-live-picture---marker-lines---marker-frame) están activadas al principio, en amarillo. Todas las demás están desactivadas.

Se ajustan en la página [`Markers`](#148-markers) (marcas) de `Extended Settings`. `Show on` elige la pantalla trasera y el visor. Cada marca tiene su propio color: amarillo, azul, verde, rojo, negro, gris o blanco. El botón `Marks` de la [fila rápida](#151-pantalla-trasera) las activa y desactiva todas juntas, en la pantalla trasera o en el visor.

### 10.1 Líneas para componer

![Cuatro tipos de marca central](images/center-marker.jpg)

**Figura 17.** Tipos de `Center Marker`: **A** `Cross 1`, **B** `Cross 2`, **C** `Dot 1`, **D** `Dot 2`.[^scenes]

- **`Center Marker` (marca central):** el centro del encuadre. `Cross 2` está abierta en el medio para que se vea el motivo en ese punto.
- **`Horizontal Marker`, `Vertical Marker` (línea horizontal y vertical):** por el centro, a todo lo ancho o a todo lo alto, para un horizonte o una pared.
- **`Grid Marker` (cuadrícula):** dos líneas verticales y dos horizontales en los tercios.

### 10.2 Relaciones de aspecto y máscaras

![2.39:1 con una máscara del 50 % y 9:16 con una máscara del 100 %](images/masks.jpg)

**Figura 18.** **A** 2.39:1 con `Mask 50%`, **B** 9:16 con `Mask 100%`.[^scenes]

`Aspect Marker` (marca de formato) en la página [`Frames and Masks`](#149-frames-and-masks) (marcos y máscaras) muestra qué conserva otro formato de la imagen. Con un color, dibuja dos líneas en los bordes de esa parte. Como máscara, oscurece lo que queda fuera: `Mask 100%` es negra; `Mask 25%` deja ver casi todo, por ejemplo una pértiga antes de que entre en el encuadre.

`Marker Aspect Ratio` (relación de aspecto) tiene 15 relaciones de 9:16 a 2.39:1 y, con `Custom`, una propia, de 0,01 a 9,99 para cada lado. Si la imagen ya tiene esa relación, no se dibuja nada.

### 10.3 Área segura

![Un área segura de todo el encuadre y otra dentro de 2.39:1](images/safe-area.jpg)

**Figura 19.** Área segura: **A** 90 % del lado, de todo el encuadre, **B** la misma dentro de 2.39:1.[^scenes]

`Safe Area Marker` (área segura) dibuja un marco dentro de los bordes, para títulos, logotipos y pantallas que recortan el borde. Puede ser una línea o una máscara.

- `Marker Safe Area %` cuenta `of Side` (anchura y altura, cada una por separado) u `of Area` (superficie). En EBU R 95 y SMPTE ST 2046-1, el 93 % del lado es el área de acción y el 90 %, la de títulos.
- `Safe Area Basis` (referencia) en `Aspect Marker` la coloca dentro del formato elegido en lugar de todo el encuadre, mientras la marca de formato esté activada.

### 10.4 Marcos propios

![Dos marcos para 9:16 y 4:5 a la vez, y un marco para un logotipo](images/user-markers.jpg)

**Figura 20.** Marcas propias: **A** 9:16 y 4:5 a la vez, **B** el lugar de un logotipo.[^scenes]

Tres [marcas propias](#1410-user-markers) dibujan cada una un marco de cualquier tamaño en cualquier lugar: un segundo y un tercer formato, el lugar de un logotipo o de un rótulo, una ventana para un gráfico.

- **Tamaño:** anchura y altura en puntos, la mayor parte de un área con una relación de aspecto dada, o del 50 al 150 % de la anchura y la altura de un área.
- **Posición:** desde el centro, desde la esquina superior izquierda, o centrada en otra marca propia.
- **Los puntos** se cuentan en un encuadre que siempre tiene 1080 de alto. Tiene 2048 de ancho en 17:9, 1920 en 16:9, 1620 en 3:2, 1440 en 4:3 y 1080 en 1:1. Por eso un marco señala la misma parte de la imagen en todos los tamaños de vídeo y en ambas pantallas.

<!-- en: 9bb93950 -->

## 11. Ajustes de los diagramas

No todos los ajustes actúan sobre todos los diagramas:

| Ajuste | Forma de onda, RGB, YPbPr | Vectorscopio | Histograma | Diagrama CIE |
| --- | --- | --- | --- | --- |
| Tamaño, posición, `Scale` | Página `Waveform Settings` | Página `Vectorscope Settings` | Como la forma de onda | Como el vectorscopio |
| Opacidad | Sí | Sí | Sí | Sí |
| `Gain` | Sí | Sí | No | No |
| `Y Position` | Sí | No | No | No |
| `Attack`, `Persistence` | Sí | Sí | No | No |

### 11.1 Tamaño y posición

![Pantalla trasera con una forma de onda en los tamaños Normal, 2x y Fullscreen](images/sizes.jpg)

**Figura 21.** Tamaños en la pantalla trasera: **A** `Normal`, **B** `2x`, **C** `Fullscreen` (pantalla completa).[^scenes]

![Visor con una forma de onda en los tamaños Normal, 2x y Fullscreen](images/sizes-finder.jpg)

**Figura 22.** Los mismos tamaños en el visor.[^scenes]

| Diagrama | Tamaño | Puntos de la pantalla | Parte de la imagen, pantalla trasera | Parte de la imagen, visor |
| --- | --- | --- | --- | --- |
| Forma de onda | `Normal` | 256 x 128 | 25 x 22 % | 18 x 16 % |
| Forma de onda | `2x` | 512 x 256 | 50 x 44 % | 36 x 32 % |
| Forma de onda | `Fullscreen` | 1024 x 512 | 100 x 89 % | 73 x 65 % |
| RGB, YPbPr | `Normal` | 192 x 128 | 19 x 22 % | 14 x 16 % |
| RGB, YPbPr | `2x` | 384 x 256 | 38 x 44 % | 27 x 32 % |
| RGB, YPbPr | `Fullscreen` | 768 x 512 | 75 x 89 % | 55 x 65 % |
| Vectorscopio | `Normal` | 256 x 256 | 25 x 44 % | 18 x 32 % |
| Vectorscopio | `2x`, `Fullscreen` | 512 x 512 | 50 x 89 % | 36 x 65 % |

- `Size: LCD/VF` (tamaño) es un solo ajuste para ambas pantallas. La forma de onda y el vectorscopio tienen cada uno el suyo.
- El vectorscopio tiene el mismo número de puntos con `2x` y con `Fullscreen`: con `2x` está a un lado y con `Fullscreen`, en el centro de la imagen. Con `Gain` `4x` solo tiene el tamaño `Normal`.
- El histograma tiene los puntos de la forma de onda; en RGB, los del parade. El diagrama CIE tiene los del vectorscopio.
- Un diagrama tiene el mismo número de puntos en ambas pantallas. El visor muestra la imagen con más puntos, así que el diagrama cubre una parte menor.
- Una forma de onda en `Fullscreen` llena el ancho solo en la pantalla trasera. En el visor ocupa unas tres cuartas partes: la pantalla amplía los diagramas en pasos enteros, y el siguiente sería más ancho que la imagen.
- El tamaño cambia la presentación, no la medición. Con `Normal`, dos columnas de la forma de onda comparten un punto.
- `Position` (posición) coloca el diagrama a la derecha (`Right`) o a la izquierda (`Left`) en ambas pantallas. Una posición [elegida con el dedo](#153-mover-un-diagrama) solo vale para la pantalla trasera.

### 11.2 Opacidad

![Opacidad 100 %, 60 % y 20 %](images/opacity.jpg)

**Figura 23.** Opacidad: **A** 100 %, **B** 60 % (`Standard`), **C** 20 %.[^scenes]

`WFM Opacity Level` (nivel de opacidad) determina cuánto tapa el diagrama la imagen.

### 11.3 Gain e Y Position de la forma de onda

![Una pantalla verde con ganancia 1x, 2x y 4x](images/gain.jpg)

**Figura 24.** Una pantalla verde: **A** `Gain` `1x`, **B** `2x` desde 15 %, **C** `4x` desde 30 %.[^scenes]

| `Gain` | Rango mostrado | Una línea | Líneas de la escala |
| --- | --- | --- | --- |
| `1x` | 100 % | 0,8 % | cada 25 % |
| `2x` | 50 % | 0,4 % | cada 10 % |
| `4x` | 25 % | 0,2 % | cada 5 % |

`Y Position` (posición vertical) es el nivel del borde inferior del diagrama: `0%`, `15%`, `30%`, `45%` o `50%`, y con `4x` también `60%` y `75%`. La tabla vale para el rango completo de la señal. En Canon Log y Canon Log 3 la escala es más corta: `2x` muestra alrededor del 58 % de ella, `4x` alrededor del 29 %, y el nivel más bajo puede apartarse hasta 7 puntos porcentuales del valor de `Y Position`. Lea los números de las líneas.

Los niveles fuera del rango no se muestran, así que un recorte puede quedar fuera de la vista. Vuelva a `1x` antes de juzgar la exposición.

Aquí `Gain` hace más fina la medición: las 128 líneas se reparten en un rango menor. Para la lectura más fina de un nivel, use `4x` y ponga `Y Position` justo por debajo.

### 11.4 Gain del vectorscopio

| `Gain` | Celdas mostradas | Recuadros y círculo |
| --- | --- | --- |
| `1x` | 256 x 256, todas | Visibles |
| `2x` | 128 x 128 del centro | Fuera |
| `4x` | 64 x 64 del centro | Fuera |

Este `Gain` solo amplía el centro en la pantalla, y el recuento es el mismo. Los colores poco saturados se leen mejor, pero la medición no es más fina. La cruz y la línea de tono de piel siguen visibles. El tamaño del diagrama no cambia. `4x` solo está disponible con el tamaño `Normal`.

### 11.5 Attack y Persistence

![Una escena nocturna con Attack en Normal, High y Max](images/attack.jpg)

**Figura 25.** Una escena nocturna con `Attack` en **A** `Normal`, **B** `High`, **C** `Max`.[^scenes]

- **`Attack`** aumenta la intensidad de las celdas con pocos puntos. Se hacen visibles las pequeñas fuentes de luz en cuadro y los brillos especulares. Los niveles no cambian, pero el trazo ya no muestra qué tamaño tiene una zona.
- **`Persistence`** hace que los trazos anteriores se desvanezcan poco a poco, con lo que se ven el parpadeo y los picos breves: `Short` (corta) en 8 diagramas como máximo, `Long` (larga) en 31 como máximo. Los trazos débiles desaparecen antes.

### 11.6 Scale

`Scale` (escala) activa y desactiva las líneas y los números de la forma de onda, las líneas verticales del histograma, el círculo, los recuadros, la cruz y la línea de tono de piel del vectorscopio, o la herradura y los triángulos del diagrama CIE. En HDR PQ los números pueden ser [nits](#36-escala-en-nits-para-hdr-pq). Los [niveles de la cebra](#37-niveles-de-la-cebra-en-la-forma-de-onda) tienen su propia fila.

<!-- en: 656a96ed -->

## 12. Diagramas en la reproducción

![Una foto en la reproducción con su parade RGB](images/playback.jpg)

**Figura 26.** Una foto en la reproducción con su parade RGB. `Attack` está en `High`.[^scenes]

El diagrama seleccionado aparece también sobre una foto o un clip en la reproducción. Así se comprueba una toma antes de dejar la localización, o se compara la exposición de dos planos.

1. En `Assistance Functions`, seleccione el diagrama en `WFM Function` y active `WFM: LCD` o `WFM: VF`. También se puede en modo de foto.
2. Abra la imagen en la reproducción. El diagrama aparece un momento después.
3. Un clip tiene el diagrama cuando se acaba de abrir y siempre que está en pausa. Mientras el clip se reproduce, el diagrama está oculto.
4. Con el botón INFO, elija una página sin el histograma de Canon. La página que lo muestra oculta el diagrama.

- **Qué se mide:** la imagen tal como la cámara la dibuja para la pantalla, sin los bordes negros. No se leen los datos en bruto de una foto RAW.
- **Ajustes:** tamaño, posición, tipo, ganancia, escala, opacidad y `Attack` son los de la imagen en directo. En la reproducción no hay fila rápida; cámbielos en el menú.
- **`Line+Spot`, `Spot` y `Select Line`** miden aquí toda la imagen. `Persistence` no tiene efecto.
- **Escala:** siempre en porcentaje, sin los niveles de la cebra.
- **Oculto** en el índice, con la imagen ampliada, mientras un mensaje cubre una foto, y con HDMI en 4K.
- Las fotos y los clips no se modifican.

<!-- en: 252c7d23 -->

## 13. Procedimientos de trabajo

### 13.1 Exponer Canon Log y Canon Log 3

1. Coloque una tarjeta gris en la luz principal, orientada hacia la cámara, y llene con ella el marco del spot.
2. Ajuste la exposición para que la tarjeta marque 33 %. En falso color, la tarjeta es verde.
3. Compruebe las altas luces: ningún borde superior plano donde haga falta detalle.
4. Para proteger las altas luces, baje la exposición y anote en pasos la desviación de la exposición para el etalonaje. Un paso por debajo del gris medio son unos 9 puntos porcentuales en Canon Log y Canon Log 3.

### 13.2 Exponer HDR PQ

1. Tarjeta en la luz principal, llenando el marco del spot. Expóngala al 38 %, la referencia de estas herramientas.
2. Las altas luces suelen recortarse a alrededor del 72 %, no al 100 %. Busque ahí el borde plano.
3. En falso color, amarillo y rojo señalan el último tramo antes del recorte.

### 13.3 Relación entre luz principal y relleno

1. Coloque la tarjeta gris en el lugar de la cara y no cambie su ángulo. Llene con ella el marco del spot.
2. Apague la luz de relleno o bloquéela con una bandera. Ajuste la exposición para que la tarjeta marque su nivel de referencia.
3. Mida ahora solo el relleno. Abra el diafragma hasta que la tarjeta vuelva a marcar el mismo nivel y cuente los pasos.
4. Esa diferencia es la relación entre luz principal y relleno: un paso es 2:1, dos pasos son 4:1.

Ambas lecturas se hacen al mismo nivel, por lo que la forma de la curva no influye. Si la luz principal y el relleno se suman en el lado claro de la cara, el contraste visible entre el lado claro y el lado en sombra es mayor: con una relación de 2:1 es de 3:1.

### 13.4 Balance de blancos con parade y vectorscopio

1. Llene el encuadre con una tarjeta blanca o gris en la luz de la escena. Evite el recorte.
2. Parade RGB: cambie la temperatura de color hasta que rojo y azul tengan la misma altura, y después la corrección verde-magenta hasta que el verde coincida con ellos.
3. Vectorscopio con `Gain` `4x`: el trazo debe estar en el centro. Así se detectan desviaciones más pequeñas que con el parade a `1x`.

### 13.5 Igualar cámaras

1. Use en ambas cámaras la misma gamma, el mismo espacio de color, el mismo rango de señal y la misma LUT de visualización, y filme la misma carta en la misma luz.
2. Iguale primero la tarjeta gris: el nivel con el spot y después el balance de blancos como en 13.4.
3. Compare en el vectorscopio las direcciones y distancias de los colores de la carta con el mismo `Gain`.
4. Compare el negro y el blanco de la carta en la forma de onda.

Si la otra cámara se mide con otro monitor, compare las lecturas en porcentaje y compruebe que ambos usan el mismo rango para Log.

### 13.6 Uniformidad de una pantalla verde

1. Llene el encuadre con la pantalla verde, sin el motivo.
2. Forma de onda con `Gain` `4x`. Ponga `Y Position` justo por debajo del trazo, por ejemplo en `30%`.
3. Ajuste las lámparas hasta que el trazo sea horizontal y estrecho. Una pendiente es una caída de luz a lo ancho del encuadre. Un trazo grueso es una caída de arriba abajo, arrugas o ruido. [Select Line](#35-select-line) a distintas alturas permite distinguirlos.
4. Vuelva a poner `Gain` en `1x`.
5. Parade RGB: el verde debe estar claramente por encima del rojo y el azul, y no debe recortarse.

En la figura 24, el nivel de la pantalla verde baja de alrededor del 45 al 36 %. Con `1x` es fácil pasarlo por alto.

### 13.7 Recorte en un canal

1. Parade RGB con `Gain` `1x`.
2. Busque un borde superior plano en un canal, típico de luz roja de escenario, LED azules o ropa saturada.
3. Baje la exposición o la luz hasta que aparezca textura en el borde. La forma de onda sola puede parecer aún segura.
4. En Log y HDR PQ, tenga en cuenta el límite del parade descrito en el [capítulo 4](#4-parade-rgb-e-ypbpr).

### 13.8 Encuadrar para varios formatos a la vez

Para un máster en 16:9 que también se entrega en 4:5 y 9:16:

1. Página `Markers`, `User Markers` (marcas propias): abra `User Marker 1` y elija un color (`Color`).
2. `Size` (tamaño): ponga `Size Method` en `Ref. Area & Ratio`. Deje `Reference Area` en `Whole Picture` (toda la imagen) y ponga `Aspect Ratio` en `9:16`.
3. Haga lo mismo con `User Marker 2` en otro color, con `4:5`.
4. Deje `Position` como está: ambos marcos están en el centro.
5. Mantenga las caras y los títulos dentro del marco estrecho. La parte entre ambos marcos solo se pierde en 9:16.

Para un solo formato, `Aspect Marker` con `Mask 50%` o `Mask 75%` se valora más rápido.

### 13.9 Luz saturada para una entrega en Rec. 709

1. Ajuste Canon Log 3 o Canon Log, encuadre la luz o la pared LED y mida con el [diagrama CIE](#7-diagrama-cie).
2. Los puntos fuera del triángulo de BT.709 se recortarán, o habrá que comprimirlos en el etalonaje.
3. Si no es lo que quiere, haga la luz menos saturada o mézclela con blanco. Pulse `Measure again` y compare.
4. Compruebe el recorte por separado con el [parade RGB](#137-recorte-en-un-canal): el diagrama CIE no dice nada de la luminosidad.

<!-- en: d92c495f -->

## 14. Páginas del menú

Los botones, los diales y el control táctil funcionan como en el menú de Canon. SET abre la lista de una fila, el dial selecciona, SET acepta el valor y MENU lo deja como estaba. El dial principal o un toque cambian entre `Assistance Functions` y `Extended Settings` (ajustes ampliados). Una fila gris no tiene efecto en ese momento; SET muestra el motivo.

![Una lista de valores abierta](images/menu-list.png)

**Figura 27.** La lista abierta de la fila `Type`.[^drawings]

### 14.1 Assistance Functions

![Página Assistance Functions](images/menu-assistance-functions.png)

**Figura 28.** Página `Assistance Functions`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `WFM: LCD` | On, Off | Diagrama en la pantalla trasera (On: activado, Off: desactivado) |
| `WFM: VF` | On, Off | Diagrama en el visor |
| `WFM Opacity Level` | Standard (60%), 100%, 80%, 60%, 40%, 20% | [Opacidad](#112-opacidad) |
| `WFM Function` | Waveform Monitor, Vectorscope, Histogram, CIE Diagram | Qué diagrama |
| `Waveform Settings` | | Abre 14.2 |
| `Vectorscope Settings` | | Abre 14.3 (ajustes del vectorscopio) |

### 14.2 Waveform Settings

![Página Waveform Settings](images/menu-waveform-settings.png)

**Figura 29.** Página `Waveform Settings`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Size: LCD/VF` | Normal, 2x, Fullscreen | [Tamaño](#111-tamaño-y-posición) en ambas pantallas |
| `Position` | Right, Left | Gris con Fullscreen |
| `Type` | Line, Line+Spot, Select Line, RGB, YPbPr | Forma de onda, forma de onda con [spot](#9-spot), de [una línea](#35-select-line), [parade](#4-parade-rgb-e-ypbpr) |
| `Gain` | 1x, 2x, 4x | [Rango mostrado](#113-gain-e-y-position-de-la-forma-de-onda) |
| `Vertical Scale for HDR` | IRE, PQ/HLG | Escala de una imagen HDR PQ en porcentaje o en [nits](#36-escala-en-nits-para-hdr-pq) |
| `Y Position` | 0%, 15%, 30%, 45%, 50%, 60%, 75% | Nivel más bajo mostrado. Gris con 1x |
| `Select Line` | | Abre [14.11](#1411-números). Muestra el número de la línea. Gris con los demás tipos |
| `Scale` | On, Off | Líneas y números |

Sobre el histograma solo actúan el tamaño, la posición y la escala de esta página.

### 14.3 Vectorscope Settings

![Página Vectorscope Settings](images/menu-vectorscope-settings.png)

**Figura 30.** Página `Vectorscope Settings`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Size: LCD/VF` | Normal, 2x, Fullscreen | [Tamaño](#111-tamaño-y-posición) en ambas pantallas. Gris con Gain 4x |
| `Position` | Right, Left | Gris con Fullscreen |
| `Type` | Normal, Spot | Sin o con [spot](#9-spot) |
| `Gain` | 1x, 2x, 4x | [Amplía el centro](#114-gain-del-vectorscopio). 4x solo con Size Normal |
| `Scale` | On, Off | Círculo, cruz, recuadros y línea de tono de piel |

### 14.4 Extended Settings

![Página Extended Settings](images/menu-extended-settings.png)

**Figura 31.** Página `Extended Settings`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Waveform Lines` | Off, Zebra | [Niveles de la cebra](#37-niveles-de-la-cebra-en-la-forma-de-onda) en la forma de onda. Gris con cualquier otro diagrama |
| `Trace and Lines` | | Abre 14.5 (trazo y líneas) |
| `Canon Histogram` | Hide with Scope, Show | Oculta el histograma de Canon mientras se muestra un diagrama, o lo deja según los ajustes de Canon |
| `False Color` | | Abre 14.7 (falso color) |
| `Markers` | | Abre 14.8 (marcas) |
| `Button and Touch` | | Abre 14.6 (botón y control táctil) |
| `Menu Color` | Cine Orange, Red, Magenta, Blue, Purple, Yellow, Green | Color de estas páginas de menú. Se ve al cambiar de pestaña o al volver a abrir el menú |
| `Reset Position` | | Restablecer la posición. Solo después de mover un diagrama con el dedo: devuelve todos los diagramas a su lado |

### 14.5 Trace and Lines

![Página Trace and Lines](images/menu-trace-and-lines.png)

**Figura 32.** Página `Trace and Lines`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Attack` | Normal, High, Max | [Partes débiles del trazo](#115-attack-y-persistence) |
| `Persistence` | Off, Short, Long | Desvanecimiento de los trazos anteriores |

### 14.6 Button and Touch

![Página Button and Touch](images/menu-button-and-touch.png)

**Figura 33.** Página `Button and Touch`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Quick Row Button` | DOF button, SET button, Magnify button | El [botón](#155-visor) que abre la fila rápida al mantenerlo pulsado |
| `Viewfinder Hint` | On, Off | Un breve aviso en el visor que nombra ese botón |
| `Tap on Scope` | Off, 2x, 2x and Fullscreen | [Tamaños](#154-tocar-un-diagrama) que recorre un toque en el diagrama |

### 14.7 False Color

![Página False Color](images/menu-false-color.png)

**Figura 34.** Página `False Color`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Show on` | Off, LCD, VF, LCD+VF | Dónde se ve el [falso color](#8-falso-color): LCD es la pantalla trasera, VF el visor. La cebra de Canon debe estar activada. Con Off, las filas de debajo están en gris |
| `Levels` | Auto, Standard, Canon Log 3, HDR PQ | Niveles de la imagen que se muestra, o siempre los mismos |
| `Color Key` | On, Off | Leyenda de los colores |

### 14.8 Markers

![Página de menú Markers](images/menu-markers.png)

**Figura 35.** Página `Markers`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Show on` | Off, LCD, VF, LCD+VF | Dónde se ven las [marcas](#10-marcas) |
| `Center Marker` | | Muestra el color. Abre la página con `Color` y `Type` |
| `Horizontal Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Línea horizontal por el centro |
| `Vertical Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Línea vertical por el centro |
| `Grid Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Cuadrícula de tercios |
| `Frames and Masks` | | Abre 14.9 |
| `User Markers` | | Abre 14.10 |

![Página Center Marker](images/menu-center-marker.png)

**Figura 36.** Página `Center Marker`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Color` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Color de la marca |
| `Type` | Cross 1, Cross 2, Dot 1, Dot 2 | [Forma](#101-líneas-para-componer): cruces y puntos. Gris mientras el color está en Off |

### 14.9 Frames and Masks

![Página Frames and Masks](images/menu-frames-and-masks.png)

**Figura 37.** Página `Frames and Masks`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Aspect Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White, Mask 100%, Mask 75%, Mask 50%, Mask 25% | Líneas o máscara para [otro formato](#102-relaciones-de-aspecto-y-máscaras) |
| `Marker Aspect Ratio` | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, 2.39:1, 9:16, 4:5, 2:1, 1:1, Custom | Ese formato |
| `Custom Ratio W` | un número | Anchura de la relación propia. Gris si no se elige Custom |
| `Custom Ratio H` | un número | Su altura |
| `Safe Area Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White, Mask 100%, Mask 75%, Mask 50%, Mask 25% | Marco o máscara para el [área segura](#103-área-segura) |
| `Safe Area Basis` | Whole Picture, Aspect Marker | De qué es parte el área segura: toda la imagen o el formato elegido |
| `Marker Safe Area %` | 80% of Side, 88% of Side, 90% of Side, 93% of Side, 95% of Side, 80% of Area, 90% of Area, 92.5% of Area, 95% of Area | Su tamaño |

![Página con los valores de Marker Aspect Ratio](images/menu-more-values.png)

**Figura 38.** Una lista larga tiene su propia página, aquí para `Marker Aspect Ratio`.[^drawings]

Una lista de más de ocho valores se abre como una página con seis de ellos. `Selected` (seleccionado) señala el valor actual, `More values` (más valores) muestra los siguientes. SET toma un valor, MENU lo deja como estaba.

### 14.10 User Markers

![Página User Markers](images/menu-user-markers.png)

**Figura 39.** Página `User Markers`.[^drawings]

La página `User Markers` presenta los tres marcos con sus colores. Cada uno abre su propia página.

| Fila | Valores | Efecto |
| --- | --- | --- |
| `User Marker 1` | | Abre su página |
| `User Marker 2` | | Lo mismo para el segundo marco |
| `User Marker 3` | | Lo mismo para el tercer marco |

![Página de una marca propia](images/menu-user-marker-1.png)

**Figura 40.** Página `User Marker 1`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Color` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Color del marco |
| `Size` | | Abre la página `Marker Size` (tamaño) |
| `Position` | | Abre la página `Marker Position` |
| `Reference Area` | Whole Picture, User Marker 1, User Marker 2 | Área de referencia para los dos métodos de tamaño con Ref. Area. Solo se puede elegir una marca de número menor; puede estar en Off |
| `Aspect Ratio` | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, 2.39:1, 9:16, 4:5, 2:1, 1:1, Custom | Relación de aspecto, para Ref. Area & Ratio |
| `Custom Ratio W` | un número | Anchura de la relación propia |
| `Custom Ratio H` | un número | Su altura |

![Página Marker Size](images/menu-marker-size.png)

**Figura 41.** Página `Marker Size`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Size Method` | Pixel, Ref. Area & Ratio, Ref. Area & Magn. | Puntos, la mayor parte del área de referencia con esa relación de aspecto, o porcentaje del área de referencia |
| `Width` | un número | Anchura, para Pixel |
| `Height` | un número | Altura, para Pixel |
| `Magnification (%)` | un número | Ampliación, para Ref. Area & Magn. |

![Página Marker Position](images/menu-marker-position.png)

**Figura 42.** Página `Marker Position`.[^drawings]

| Fila | Valores | Efecto |
| --- | --- | --- |
| `Position Method` | Center Coordinates, Upper-left Coordinates, Center on Marker 1, Center on Marker 2 | Desde el centro de la imagen, desde la esquina superior izquierda, o centrada en una marca de número menor |
| `Horizontal` | un número | Hacia la derecha |
| `Vertical` | un número | Hacia arriba desde el centro, hacia abajo desde la esquina |

### 14.11 Números

![Página Select Line con cuatro dígitos](images/number-page.png)

**Figura 43.** Página `Select Line`. El marco señala el dígito que se cambia.[^drawings]

La línea de `Select Line` y los números de las marcas se introducen en el mismo tipo de página. `Available Range` (rango disponible) indica los valores posibles.

| Número | Rango |
| --- | --- |
| `Select Line` | [Todas las líneas](#35-select-line) del tamaño de vídeo actual |
| `Custom Ratio W`, `Custom Ratio H` | de 0,01 a 9,99 |
| `Width`, `Height` | de 2 a 2048 y de 2 a 1080, números pares |
| `Magnification (%)` | de 50 a 150 |
| `Horizontal`, `Vertical` desde el centro | de -1024 a 1024 y de -540 a 540 |
| `Horizontal`, `Vertical` desde la esquina | de 0 a 2048 y de 0 a 1080 |

| Control | Efecto |
| --- | --- |
| Arriba, abajo, diales | Cambian el dígito del marco. Por debajo de 0, el número lleva un signo menos |
| Izquierda, derecha | Mueven el marco |
| SET | Pasa al dígito siguiente o pulsa `OK` (aceptar) o `Cancel` (cancelar) |
| Pantalla táctil | Selecciona un dígito, pulsa las flechas y los botones |

Solo `OK` guarda el número.

<!-- en: c64cf8d8 -->

## 15. Fila rápida

Una fila de botones sobre la imagen en directo, en espera y durante la grabación. Cada botón cambia el mismo ajuste que el menú. La compilación necesita la opción [quick row (en inglés)](../../../../docs/usage.md#quick-row---quick-row).

### 15.1 Pantalla trasera

![La fila rápida abierta en la pantalla trasera](images/quick-row.jpg)

**Figura 44.** La fila rápida abierta en la pantalla trasera.[^scenes]

Toque el botón con el histograma, debajo de la imagen, para abrir la fila, y la X para cerrarla. Los botones de color están activados.

| Botón | Efecto |
| --- | --- |
| `WFM Off` | Ningún diagrama en esta pantalla; se conserva la selección |
| `Waveform`, `Vectorscope` | Activa el diagrama. Si ya está activado, una pulsación da acceso a sus tipos y a su ganancia |
| `Histogram` | Muestra el [histograma](#6-histograma) |
| `CIE` | Muestra el [diagrama CIE](#7-diagrama-cie). Después el botón muestra `Measuring` y, cuando se ve el diagrama, `Measure again`: cada pulsación mide de nuevo |
| `Marks` | [Marcas](#10-marcas) activadas o no, en esta pantalla |
| `Place Locked`, `Place Free` | Posición bloqueada o libre. Con la posición libre, puede arrastrar el diagrama con el dedo |
| `< Left`, `Right >` | Pone el diagrama en el otro lado |
| `Size` | Siguiente tamaño: `Normal`, `2x`, `Fullscreen`. No aparece para el vectorscopio con `Gain` `4x` |
| `Gain` | Junto a los tipos de la forma de onda y del vectorscopio. Siguiente ganancia: `1x`, `2x`, `4x`. Para un vectorscopio de tamaño mayor, solo `1x` y `2x` |
| `Menu` | Abre la página del menú; durante la grabación, el [panel](#156-panel-durante-la-grabación) |

![Los tipos y la ganancia de la forma de onda y del vectorscopio](images/quick-row-types.jpg)

**Figura 45.** La segunda fila: **A** de la forma de onda, **B** del vectorscopio.[^scenes]

La forma de onda tiene `Line`, `Line +Spot`, `Select Line`, `RGB`, `YPbPr`. Si `Select Line` ya está activado, una pulsación abre la [fila para mover la línea](#152-fila-de-select-line). El vectorscopio tiene `Normal`, `Spot` y `Lines` para su escala. `Back` (atrás) vuelve a la primera fila.

### 15.2 Fila de Select Line

![La fila que mueve la línea, con la línea naranja a través de la frente y su forma de onda](images/quick-row-line.jpg)

**Figura 46.** La fila para mover la línea, aquí con la línea 374, marcada en naranja en la imagen. `Attack` está en `Max`.[^scenes]

Pulse `Select Line` en la fila de la forma de onda. Si ese tipo aún no estaba activado, la primera pulsación lo activa y la segunda abre la fila.

| Botón | Efecto |
| --- | --- |
| `Back` | Vuelve a los tipos de la forma de onda |
| `Up 10`, `Up 1` | Mueve la línea hacia arriba, 10 o 1. El número disminuye, porque las líneas se numeran desde arriba |
| `Line` | Muestra el número de la línea. Una pulsación la pone en el centro de la imagen |
| `Down 1`, `Down 10` | Mueve la línea hacia abajo, 1 o 10 |

- **Mantener pulsado:** en la pantalla trasera, mantenga el dedo sobre uno de los botones `Up` o `Down`; en el visor, selecciónelo y mantenga pulsado SET. Tras medio segundo, la línea sigue moviéndose, como máximo diez pasos por segundo. Una pulsación del joystick la mueve solo un paso.
- **Línea naranja y trazo:** la línea naranja se mueve con cada paso; el diagrama se actualiza un instante después.
- **En 4K y 8K** solo se pueden elegir números pares, por lo que `Up 1` y `Down 1` mueven la línea de dos en dos.
- **Visor:** mientras se mantiene pulsado SET, el número del botón no cambia. Se actualiza al soltar SET.
- **Menú:** la fila cambia el mismo número que la [página `Select Line`](#1411-números). Se conserva al apagar.

### 15.3 Mover un diagrama

En la pantalla trasera puede arrastrar un diagrama con el dedo a cualquier lugar de la imagen, en espera y durante la grabación. Un botón de la fila rápida lo permite, así que un toque accidental no mueve nada:

| Botón | Un dedo sobre el diagrama |
| --- | --- |
| `Place Locked` (posición bloqueada) | No lo mueve. Al abrir la fila siempre está bloqueado |
| `Place Free` (posición libre), en color | Lo arrastra |

![Una forma de onda sobre una cara, y la misma después de que un dedo la arrastrara sobre la camiseta](images/quick-move.jpg)

**Figura 47.** **A** La forma de onda tapa una cara; la fila está abierta y muestra `Place Free`. **B** La forma de onda se ha arrastrado sobre la camiseta y la fila está cerrada. El marco y la línea indican la posición anterior y el recorrido del dedo; no aparecen en la pantalla de la cámara.[^scenes]

1. Abra la fila y toque `Place Locked`. Cambia a `Place Free`.
2. Ponga un dedo sobre el diagrama y arrástrelo. Se queda dentro de la imagen.
3. Cierre la fila. El diagrama queda bloqueado de nuevo y su posición se conserva al apagar.

**Ejemplos**

- **Entrevista:** arrastre la forma de onda de la cara a la ropa o al fondo, para que se sigan viendo los ojos y el enfoque.
- **Rótulo inferior o logotipo:** deje libre la zona del gráfico y ponga el diagrama en una esquina del otro lado.
- **Dos diagramas alternados:** la forma de onda, la parade y el histograma comparten una posición; el vectorscopio y el diagrama CIE, otra. Ponga la forma de onda abajo y el vectorscopio arriba: al cambiar entre ellos, cada uno vuelve a su sitio.
- **De vuelta al lado:** toque `< Left` o `Right >`. `Reset Position` en la página `Extended Settings` lo hace para todos los diagramas a la vez.

`Fullscreen` no se puede mover, por lo que no están los botones de posición y lado. En el visor, un diagrama de otro tamaño está siempre a la derecha o a la izquierda.

### 15.4 Tocar un diagrama

Un toque en el diagrama puede cambiar su tamaño sin abrir la fila, también durante la grabación. Los tamaños que recorre se eligen en `Tap on Scope`, en la página [`Button and Touch`](#146-button-and-touch):

| Valor | Un toque cambia |
| --- | --- |
| `Off` | Nada. Es el valor inicial |
| `2x` | De `Normal` a `2x` y de vuelta |
| `2x and Fullscreen` | De `Normal` a `2x`, a `Fullscreen` y de nuevo a `Normal` |

- Un `Fullscreen` elegido en el menú también se deja con un toque.
- El vectorscopio con `Gain` `4x` tiene un solo tamaño, así que un toque no cambia nada. El diagrama CIE también conserva su tamaño; use `Size` en la fila rápida.
- Mientras `Tap on Scope` está activado, el enfoque táctil de Canon no funciona en la superficie del diagrama. Los botones de Canon en la pantalla funcionan como antes.
- Con `Place Free`, un dedo que se mueve arrastra el diagrama; uno que no se mueve cuenta como un toque.

### 15.5 Visor

![La fila rápida en el visor](images/quick-row-finder.jpg)

**Figura 48.** La fila rápida en el visor. Está seleccionado `< Left`; la forma de onda y las líneas de encuadre están activadas.[^scenes]

| Control | Efecto |
| --- | --- |
| Botón elegido, mantenido un segundo | Abre y cierra la fila |
| Dial, o joystick hacia la izquierda o la derecha | Pasa de un botón a otro |
| SET o una pulsación del joystick | Acciona el botón seleccionado |

El botón de color es el seleccionado. Una barra amarilla señala lo que está activado. La fila se cierra tras 8 segundos de inactividad. En el visor, solo la primera fila tiene `Menu`. `Histogram` y `CIE` están en la fila del vectorscopio: pulse `Vectorscope`, y otra vez si su fila no se ha abierto. `Select Line` abre también aquí la [fila para mover la línea](#152-fila-de-select-line). El botón elegido abre la fila también en la pantalla trasera.

**Elegir el botón:** `Quick Row Button` en la página [`Button and Touch`](#146-button-and-touch) tiene `DOF button` (botón de previsualización de la profundidad de campo, el valor inicial), `SET button` (SET) y `Magnify button` (botón de ampliación). Elija el que alcance bien con el ojo en el visor. Una pulsación corta conserva la función de Canon, pero sobre la imagen en directo de un vídeo, SET y el botón de ampliación actúan al soltarlos, ya no al pulsarlos. En modo de foto y con HDMI no cambia nada. En la [fila para mover la línea](#152-fila-de-select-line), SET mantenido mueve la línea; vaya antes a `Back`.

![El aviso en el visor](images/quick-hint.jpg)

**Figura 49.** El aviso en el visor, aquí para el botón de previsualización de la profundidad de campo.[^scenes]

**Aviso:** un segundo después de mirar por el visor, una línea nombra este botón durante tres segundos. Aparece las cinco primeras veces después de encender la cámara, nunca durante la grabación. Una vez abierta la fila en el visor, el aviso ya no aparece. `Viewfinder Hint` lo activa de nuevo.

### 15.6 Panel durante la grabación

![El panel sobre la imagen en directo, con una página y con una lista abierta](images/panel.jpg)

**Figura 50.** El panel en la pantalla trasera: **A** la primera página, **B** la lista de `WFM Function`.[^scenes]

Durante un clip, Canon no abre ningún menú. El botón `Menu` muestra entonces las páginas del [capítulo 14](#14-páginas-del-menú) como un panel sobre la imagen en directo, con las mismas filas y valores. Nunca aparece en la grabación.

| | Pantalla trasera | Visor |
| --- | --- | --- |
| Elegir una fila | Tocarla | Dial o joystick, después SET o una pulsación del joystick |
| Filas de hasta tres valores | Cada toque toma el valor siguiente | Cada pulsación toma el valor siguiente |
| Listas más largas | Se abren. La marca amarilla está en el valor actual | Igual |
| Página anterior | `Back` | `Back`, encima de la primera fila |
| Más filas | `Up`, `Dn` (arriba, abajo) | Seguir más allá de la última fila |
| Cerrar | X | X en la primera página, o el botón que abre la fila rápida |

- El panel se abre en el lado sin diagrama, para que se vea el efecto de un cambio. Cubre parte de un diagrama más grande.
- Una fila gris indica durante dos segundos por qué no tiene efecto.
- `Select Line` cierra el panel y abre la [fila para mover la línea](#152-fila-de-select-line). Las marcas propias y los números introducidos no se pueden cambiar aquí: ajústelos en el menú antes del clip.
- El panel se cierra solo tras 8 segundos de inactividad.
- En la pantalla trasera, los botones de la cámara y los toques fuera del panel conservan la función de Canon, salvo en un diagrama que [reacciona al toque](#154-tocar-un-diagrama).

<!-- en: 6517807b -->

## 16. Límites

### 16.1 Cuándo no está disponible una herramienta

| Situación | Comportamiento |
| --- | --- |
| Modo de foto | Sin diagrama ni falso color sobre la imagen en directo. Las marcas y los [diagramas en la reproducción](#12-diagramas-en-la-reproducción) funcionan. |
| 8K MP4, 4K a 100p y 120p | Forma de onda, parade y vectorscopio solo con la [opción para estos modos](#165-8k-mp4-y-4k-a-100p-y-120p). Todos los demás modos de vídeo, también 8K RAW, los tienen sin esta opción. En una prueba en una cámara, el histograma y el diagrama CIE funcionaron en 8K MP4. En 4K a 120p el histograma funcionó en espera, pero el diagrama CIE no apareció. No se ha probado 4K a 100p. |
| HLG | Sin diagrama CIE ni escala en nits. |
| Pantalla conectada por HDMI | Sin diagrama. Sin falso color en la pantalla externa. |
| La cámara avisa de calor | El diagrama se detiene hasta que la cámara se haya enfriado. |
| Búfer de grabación lleno en más de tres cuartas partes | El diagrama se detiene hasta que termine el clip. |
| Imagen ampliada | El diagrama se oculta. Las marcas se ocultan en el modo de foto; en vídeo permanecen. |
| Control rápido, menús | El diagrama y el falso color se ocultan. |
| Reproducción | Solo el [diagrama seleccionado](#12-diagramas-en-la-reproducción), sobre una foto o un clip en pausa. |
| Página Battery info. de Canon | No disponible mientras se usan las páginas del menú. |
| Recorte XPan, sonidos personalizados | No se pueden incluir en la misma compilación. |
| Firmware anterior a `1.8.1` | Ninguna de estas herramientas. |
| Firmware desde `1.8.1`, pero no `2.2.1` | Todas las herramientas. Están preparadas, pero todavía no han funcionado en una cámara. |
| Idioma | Los nombres en la pantalla están en inglés en todos los idiomas del menú. |

### 16.2 Forma de onda: medida por hardware, no por el procesador

Sobre la imagen en directo, el recuento lo hace la unidad de forma de onda de la cámara. La alternativa es que el procesador cuente los puntos de una copia reducida de la imagen en directo. Estas herramientas no lo hacen para la forma de onda; la comparación muestra qué supone la elección. Los datos valen para una EOS R5 con firmware `2.2.1` en todos los modos de vídeo, excepto 8K MP4 y 4K a 100p y 120p: ahí el hardware cuenta una [copia pequeña](#165-8k-mp4-y-4k-a-100p-y-120p).

| | Unidad de forma de onda (estas herramientas) | Procesador |
| --- | --- | --- |
| Fuente | Imagen en directo, 2048 x 1080 o 4096 x 2160 | Copia de 1024 x 576 |
| Valores en un diagrama | 2.211.840 con 2048 x 1080 | 147.456 |
| Columnas | 512 | 512 |
| Paso vertical más fino | 0,8 % con `1x`, 0,4 % con `2x`, 0,2 % con `4x` | 0,4 % |
| Carga | El procesador no realiza el recuento. Pone en marcha la unidad, dibuja las líneas y calcula `Attack` y `Persistence` | Unos 14 ms por diagrama, un tercio de un núcleo con 24 diagramas por segundo |
| Batería y calor | | Se espera un consumo mayor por la carga. No se ha medido |

Con 15 veces el número de valores, la unidad cuenta también altas luces pequeñas y líneas finas que la copia pierde o promedia. Con `1x`, el diagrama del procesador tiene mayor resolución vertical. Con `2x` la unidad es igual de fina, en la mitad del rango; con `4x`, el doble de fina, en un cuarto. Para la lectura más fina de un nivel, use `Gain` `4x` con `Y Position`.

### 16.3 Vectorscopio: medido por hardware, no por el procesador

| | Unidad de forma de onda (estas herramientas) | Procesador |
| --- | --- | --- |
| Fuente | Imagen en directo, 2048 x 1080 o 4096 x 2160 | Copia de 1024 x 576 |
| Valores de color en un diagrama | 1.105.920 con 2048 x 1080 | 294.912 como máximo |
| Celdas | 256 x 256 | 256 x 256 |
| Carga | El procesador no realiza el recuento | Más cálculo por valor que en la forma de onda. El tiempo no se ha medido para el vectorscopio por separado |
| Batería y calor | | Se espera un consumo mayor por la carga. No se ha medido |

Ninguno es más nítido: a partir de la misma imagen, ambos dieron el mismo diagrama, celda por celda, en tres imágenes en directo comparadas en una cámara. La unidad recoge unas cuatro veces el número de valores de color, así que las zonas pequeñas de color aparecen con más seguridad. En ambos, `Gain` amplía sin aumentar la resolución de la medición, y los recuadros del 75 % quedan fuera del diagrama con `2x` y `4x`.

### 16.4 Histograma, diagrama CIE y reproducción: contados por el procesador

| Diagrama | Qué se cuenta | Con qué frecuencia |
| --- | --- | --- |
| Histograma de la imagen en directo | Nada. El procesador dibuja los valores que Canon cuenta para su propio histograma | Unas 12 veces por segundo |
| Diagrama CIE de la imagen en directo | Una copia de la imagen en directo, de 1024 puntos de ancho en la pantalla trasera, 1408 o 1600 en el visor | Una vez por medición |
| Todos los diagramas en la reproducción | La imagen tal como se muestra | Una vez por imagen |

El procesador trabaja en tramos cortos de unos 8 ms, 4 ms durante la grabación, para que los botones respondan rápido y la imagen en directo siga siendo fluida. Cuenta como máximo 300 líneas, repartidas por la imagen. Mientras tanto, la unidad de forma de onda descansa. En la reproducción, los diagramas tienen los mismos pasos verticales que sobre la imagen en directo, pero se cuentan menos puntos, por lo que las líneas finas y las altas luces muy pequeñas se detectan con menos seguridad. En una cámara, un histograma necesitó unos 3 ms de tiempo del procesador, y una medición CIE unos 0,2 segundos en total.

### 16.5 8K MP4 y 4K a 100p y 120p

En estos modos, la imagen en directo no pasa por la unidad de forma de onda. Con la [opción de compilación](#23-opciones-de-compilación) `--scopes-fast-modes`, la cámara cuenta en su lugar los puntos de una copia pequeña de esa imagen. La forma de onda, el parade RGB, el vectorscopio, el spot y `Select Line` funcionan entonces también aquí, en espera y durante la grabación. Una cámara ha mostrado la forma de onda, el parade y el vectorscopio en 8K MP4 y en 4K a 120p. En estos modos, el spot y `Select Line`, así como 4K a 100p, solo se han probado en un PC.

| | 8K MP4, 4K a 100p y 120p | Todos los demás modos de vídeo |
| --- | --- | --- |
| Opción de compilación | `--scopes-fast-modes` | `--scopes` |
| Firmware | `1.8.1` o posterior | `1.8.1` o posterior |
| Fuente | Copia de 640 x 360 puntos, 640 x 338 en 17:9, 8 bits | Imagen en directo, 2048 x 1080 o 4096 x 2160, 10 bits |
| Columnas de la forma de onda | 256, con `Select Line` 512 | 512 |
| Diagramas nuevos | Unos 12 por segundo | Hasta unos 25 por segundo |

No hay nada nuevo que ajustar. El tamaño, la posición, la ganancia, la opacidad, la escala y la barra rápida funcionan como en los demás modos. En la práctica cambia lo siguiente:

- **Movimiento:** el trazo se mueve a pequeños pasos y es un poco más tosco.
- **Altas luces pequeñas:** un borde claro muy fino o una luz pequeña puede faltar en el diagrama. La grabación no se ve afectada. Compruebe esos puntos también con la cebra de Canon.
- **`Gain`:** `4x` muestra el trazo el doble de alto que `2x`, pero apenas hace visibles niveles más finos, porque la copia solo tiene 8 bits.
- **`Select Line`:** el diagrama muestra la línea de la copia más cercana a la suya. Números vecinos pueden dar el mismo trazo.
- **`Persistence`:** los trazos anteriores permanecen más tiempo, con `Long` hasta unos 2,5 segundos.
- **Pausas:** la imagen en directo y la grabación tienen prioridad. Cuando la propia cámara necesita una de las unidades, por ejemplo al comienzo de un clip, el diagrama se queda quieto un segundo y después desaparece. Vuelve por sí solo, normalmente en unos tres segundos después de que la unidad quede libre.
- **Menos columnas:** si el recuento tarda demasiado, la forma de onda tiene solo 160 columnas hasta que la imagen en directo empiece de nuevo, por ejemplo después de abrir el menú.

<!-- en: 462d9b75 -->

## 17. Solución de problemas

### 17.1 No hay diagrama

Compruebe en este orden:

1. La cámara está en modo de vídeo. En modo de foto solo hay diagramas en la reproducción.
2. `WFM: LCD` o `WFM: VF` está activado, según la pantalla que use.
3. En la pantalla trasera: se muestra una página de INFO con información.
4. No hay ningún cable en la toma HDMI.
5. En 8K MP4 y en 4K a 100p y 120p: la compilación tiene la [opción para estos modos](#165-8k-mp4-y-4k-a-100p-y-120p). Para el diagrama CIE, HLG está desactivado.
6. La imagen no está ampliada y el control rápido está cerrado.
7. No se muestra ningún aviso de sobrecalentamiento.
8. En la [reproducción](#12-diagramas-en-la-reproducción): el clip está en pausa, la imagen no está ampliada y la página de INFO no es la del histograma.
9. Después de un fallo, la cámara intenta por sí sola volver a mostrar el diagrama, tras 2 segundos, luego tras 5 y después cada 10. Con el histograma y el diagrama CIE lo intenta cada 5 segundos.
10. En 8K MP4 y en 4K a 100p y 120p: si pasados unos diez segundos sigue sin haber diagrama, termine la grabación, apague la cámara y vuelva a encenderla. La [posible causa](#175-filas-grises-y-opciones-que-faltan).

### 17.2 El diagrama desaparece durante la grabación

El búfer de grabación estaba lleno en más de tres cuartas partes, o la cámara mostró un aviso de sobrecalentamiento. La grabación continúa. Si el motivo fue el búfer, el diagrama vuelve después del clip. En 8K MP4 y en 4K a 100p y 120p también puede [interrumpirse](#165-8k-mp4-y-4k-a-100p-y-120p) unos segundos, por ejemplo al comienzo de un clip. En ese caso vuelve durante la grabación.

### 17.3 Lecturas inesperadas

| Observación | Causa |
| --- | --- |
| La escala no va de 0 a 100 | `Gain` está en `2x` o `4x` |
| El negro no está al 0 % | Canon Log y Canon Log 3 lo suben a alrededor del 7 % |
| El blanco no llega al 100 % | Canon Log 3 puede recortar por debajo de ese nivel, según el ISO, y HDR PQ suele hacerlo, véase [3.2](#32-escala-y-niveles-de-referencia) |
| El trazo se ve mal | Aumente la opacidad o ponga `Attack` en `High` |
| El trazo de `Select Line` es débil | Una sola línea aporta pocos puntos. Ponga `Attack` en `High` o `Max` |
| No hay recuadros en el vectorscopio | `Gain` está en `2x` o `4x`, o `Scale` está desactivado |
| Los números llegan hasta 10000 | `Vertical Scale for HDR` está en `PQ/HLG`: la escala está en [nits](#36-escala-en-nits-para-hdr-pq) |
| Líneas continuas con `Z1` o `Z2` | `Waveform Lines` está en `Zebra` |
| El histograma está cortado arriba | Una superficie grande y uniforme. Una columna está llena con alrededor del 3 % de todos los puntos |
| El diagrama CIE no sigue la imagen | Se [mide una vez](#7-diagrama-cie). Pulse `Measure again` en la fila rápida |
| `Spot` o `Select Line` muestra toda la imagen | En la reproducción, ambos miden toda la imagen |

### 17.4 No hay falso color, o los colores están en un nivel equivocado

- **Sin colores:** la opción Zebra del menú de Canon está desactivada, la cámara no está en modo de vídeo o `Show on` en la página [`False Color`](#147-false-color) no incluye esta pantalla.
- **Nivel equivocado:** `Levels` no está en `Auto` y no corresponde a la imagen.

### 17.5 Filas grises y opciones que faltan

- SET en una fila gris muestra el motivo. El número de `Select Line` solo se puede cambiar con `Type` en `Select Line`. `Y Position` necesita `Gain` `2x` o `4x`. Para cambiar el tamaño del vectorscopio, `Gain` debe estar en `1x` o `2x`. `Position` no tiene efecto con `Fullscreen`. `Gain`, `Attack` y `Persistence` no actúan sobre el histograma ni sobre el diagrama CIE. Los números de una marca propia dependen de su `Size Method` y su `Position Method`.
- En [8K MP4 y en 4K a 100p y 120p](#165-8k-mp4-y-4k-a-100p-y-120p), las filas `WFM: LCD` y `WFM: VF` pueden estar grises y mostrar `Switch the camera off and on to use this function.` (apague y encienda la cámara para usar esta función). Puede ocurrir cuando está seleccionada la forma de onda, el parade o el vectorscopio: una unidad de la cámara no ha respondido durante tres segundos. Apague la cámara y vuelva a encenderla. Hasta entonces, los diagramas de todos los demás modos de vídeo siguen funcionando. En una compilación con los diagramas en la reproducción, las filas no están grises y no muestran nada; solo falta el diagrama. Hasta ahora esto solo ha ocurrido en pruebas en un PC.
- Las filas y los botones de una herramienta que [no está en la compilación](#23-opciones-de-compilación) no aparecen.
- La opción `Assistance Functions` aparece unos segundos después del arranque. Si la opción se sigue llamando Battery info., la compilación no incluye las páginas del menú o no se ha iniciado.

### 17.6 Los ajustes no se conservaron

Los ajustes se escriben en la tarjeta SD dos segundos después del último cambio, nunca durante una grabación. Lo que cambie durante un clip se escribe después. Si se apaga antes, el cambio se pierde. Si no se puede escribir en la tarjeta, la cámara lo intenta de nuevo más tarde; compruebe si está llena o bloqueada. Otra tarjeta tiene sus propios ajustes.

### 17.7 SET o el botón de ampliación reacciona más tarde

Ese botón está elegido en `Quick Row Button`. Sobre la imagen en directo de un vídeo, su pulsación corta actúa al soltarlo, porque la cámara espera a saber si lo [mantiene pulsado](#155-visor). Elija `DOF button` para que ambos reaccionen como antes.

[^scenes]: Escena: generada por IA, CC0 1.0. Diagramas y dibujo: GPL-2.0-or-later.
[^drawings]: Dibujo: GPL-2.0-or-later, como el resto del proyecto.
