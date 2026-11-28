# Guía de exposición — FullDemoTemplateOGL

Esta guía explica **dónde está** y **cómo funciona** cada sistema que se pidió:
skydome, modelos, construcción, animaciones, líquido, navegación, clases,
evento climático y jugabilidad. Los números de línea corresponden a los
archivos después de dejar los comentarios en formato de guía.

> Nota: todas las modificaciones de esta pasada fueron **solo comentarios**.
> No se cambió la lógica ni los valores del juego.

---

## 0. Cómo compilar y ejecutar

- Proyecto CMake: `CMakeLists.txt` (raíz).
- Entorno recomendado en Windows: abrir la carpeta con Visual Studio (CMake),
  compilar `FullDemoTemplateOGL` en Release.
- **Importante:** los recursos (`models/`, `shaders/`, `skydome/`, `fnf/`,
  `textures/`, `billboards/`) están en
  `DemoTemplateOGL/DemoTemplateOGL/`. El ejecutable debe correr con esa
  carpeta como *working directory*, porque todas las rutas son relativas.
- En Linux: `./runLinux.sh` (usa CMake y GLFW).

Archivo de entrada: `DemoTemplateOGL/DemoTemplateOGL/DemoTemplateOGL.cpp`
- `wWinMain` (Windows) abre la ventana y llama a `startGameEngine` (línea 112).
- `main` (Linux/GLFW) hace lo mismo con GLFW (línea 92).
- El bucle principal está en `startGameEngine`, líneas 148–174.

---

## 1. Clases (programación orientada a objetos)

### Jerarquía principal

```text
Scene  (abstracta, Base/Scene.h)
  └── Scenario        (Scenario.h / Scenario.cpp)  ← nivel y minijuego

Model  (Base/model.h / model.cpp)
  ├── SkyDome         (SkyDome.h)      ← esfera del cielo
  ├── Terreno         (Terreno.h)      ← malla desde mapa de alturas
  │     └── Water     (Water.h)        ← líquido animado
  ├── Billboard       (Base/Billboard.h)
  │     └── Billboard2D (Billboard2D.h) ← HUD en pantalla
  └── CollitionBox    (CollitionBox.cpp) ← caja de colisión visible

Texto                 (Texto.h / Texto.cpp)      ← texto con atlas de fuentes
Animation / Animator / Bone                      ← animación esquelética
KDTree / CollitionDetection                      ← colisiones AABB / SAT
AudioManager (singleton)                         ← música y efectos
spritesec                                        ← animación 2D por frames
Camera (singleton)                               ← cámara del jugador
```

### Dónde se ve la POO

| Concepto | Dónde | Qué demuestra |
|---|---|---|
| Herencia | `class Scenario : public Scene` (Scenario.h:21) | reutiliza la interfaz y el update base |
| Herencia | `class SkyDome : public Model` (SkyDome.h:18) | reutiliza malla, textura y shader |
| Herencia | `class Terreno : public Model` (Terreno.h:11) | reutiliza dibujo y colisiones |
| Herencia | `class Water : public Terreno` (Water.h:21) | reutiliza la malla del terreno |
| Herencia | `class Billboard2D : public Billboard` (Billboard2D.h:13) | HUD 2D |
| Polimorfismo | `virtual void Draw()` en `Model`, `SkyDome`, `Terreno`, `Water` | cada clase dibuja distinto |
| Polimorfismo | `virtual Scene* Render()` y `virtual int update()` en `Scene` | el motor solo conoce `Scene*` |
| Composición | `Scenario` tiene `sky`, `terreno`, `water`, vectores de modelos y HUD | una escena está formada por objetos |
| Singleton | `AudioManager::get()` (AudioManager.cpp:6), `Camera::getInstance()` | un solo recurso global |
| Encapsulamiento | `Model` guarda `attributes`, `meshes`, `textures_loaded` como privados | se accede por métodos |

**Frase para el profe:** “El motor trabaja con un `Scene*`; `Scenario` hereda
de `Scene` y sobrescribe `update()` y `Render()`. Así se pueden agregar otros
niveles sin tocar el bucle principal.”

---

## 2. Skydome / Skybox

### Archivos
- `SkyDome.h` — clase completa (constructor, dibujo y shader).
- `Scenario.cpp:62-69` — creación de los dos skydomes.
- `Scenario.cpp:1664-1668` — elección día/noche en `Render()`.
- `Base/Scene.h:49-53` — rotación lenta del cielo.

### Cómo funciona

1. **Construcción del domo** (`SkyDome.h:22`):
   - `UTILITIES_OGL::Esfera(stacks, slices, radio, 0.5, 1)` genera los vértices,
     normales y UV de una **media esfera** (de 0.5 a 1 en latitud).
   - En `Scenario.cpp:68` se crea con `stacks = 32`, `slices = 32`, `radio = 20`.
2. **Textura equirectangular**: la imagen del cielo es una panorámica 360°.
   Para que el domo no muestre el “piso” de la foto, se usa solo la mitad
   superior de la UV:
   ```cpp
   for (Vertex& vert : vertices)
       vert.TexCoords.y *= 0.5f;
   ```
   (`SkyDome.h:33-35`)
3. **Shader**: usa `shaders/models/1.model_loading.vs` y `.fs` (se cargan como
   `.vsgl`/`.fsgl`; el motor agrega “gl” a la ruta, ver
   `Base/shaderGL33.cpp:20-23`).
4. **Dibujo siempre al fondo** (`SkyDome.h:82-86`):
   ```cpp
   setDepthTest(false);
   Model::Draw(shader, 0);
   setDepthTest(true);
   ```
   Se dibuja primero en `Scenario::Render()` y sin test de profundidad, por eso
   nunca tapa al terreno ni a los modelos.
5. **Sigue a la cámara** (`SkyDome.h:100-103`): el modelo se traslada a
   `cameraPosition` (con `y - 5`) para que el cielo parezca infinito.
6. **Rotación** (`Base/Scene.h:50-53`): cada frame se suma
   `1.5 * deltaTime / 100` grados y se aplica con `setRotY(angulo)`.

### Día / noche (evento climático)
- `sky` = `skydome/dramatic_twilight_sunset.png` (atardecer).
- `skyNight` = `skydome/night_sky.png` (noche).
- En `Scenario::Render()`:
  ```cpp
  if (rhythmMode && skyNight) skyNight->Draw();
  else sky->Draw();
  ```
  Es decir, **al entrar al minijuego el cielo cambia a noche** y al salir vuelve
  al atardecer.

### Cómo cambiarlo en vivo
- Otra textura: cambiar la ruta en `Scenario.cpp:68` o `:69`.
- Más suavidad: subir `stacks/slices` (ej. 48/48).
- Más grande: cambiar el radio `20`.
- Cambiar la velocidad de giro: `1.5` en `Base/Scene.h:50`.

---

## 3. Modelos

### Archivos
- Carga: `Base/model.cpp`
  - `Model::loadModel` línea 545 (Assimp lee GLB/FBX/OBJ).
  - `Model::processNode` línea 569 (recorre nodos).
  - `Model::processMesh` línea 587 (vértices, UV, normales, huesos, materiales).
  - `Model::clone` línea 909 (copia sin releer el archivo).
- Colocación: `Scenario.cpp:161-902` (`InitGraph`).
- Dibujo: `Base/model.cpp:142` y `163`.

### Cómo se carga un modelo
```cpp
Model* m = new Model("models/Modelos de blender/Archivo.glb", camara);
glm::vec3 pos(x, terreno->Superficie(x, z) + offset, z);
m->setTranslate(&pos);       // posición actual
m->setNextTranslate(&pos);   // posición del siguiente frame
m->setScale(&escala);
m->setRotY(giro);
ourModel.emplace_back(m);
```
- `setTranslate` y `setNextTranslate` deben empezar iguales. Si
  `nextTranslate` queda en (0,0,0), el primer update teletransporta el modelo.
- Las copias usan `clone()` para compartir mallas y texturas.
- `ignoreAABB = true` = decorado: no bloquea al jugador.

### Modelos del mapa y su ubicación

| Modelo | Archivo / línea | Posición / escala |
|---|---|---|
| Cerezo | `Scenario.cpp:175-197` | (0, suelo, 21), escala 0.35, rotX 90 |
| 5 Torii | `Scenario.cpp:199-224` | z = -75…-7, escala 0.0056 |
| 8 postes | `Scenario.cpp:226-252` | x = ±9, z = -70…-10, escala 0.7 |
| 33 árboles | `Scenario.cpp:254-305` | 6 fijos + 27 aleatorios, escala 0.12 |
| Fuente | `Scenario.cpp:320` | (-28.25, 68.5), escala 12 |
| Calistenia | `Scenario.cpp:338` | (20, 86), escala 12 |
| Juego de madera | `Scenario.cpp:356` | (43, 94), escala 18 |
| Sube y baja | `Scenario.cpp:374` | (31, 100), escala 12 |
| Gazebo | `Scenario.cpp:392-480` | (-88, 46), escala 30 |
| 48 matas de césped | `Scenario.cpp:482-533` | 16 fijas + 32 aleatorias |
| Banca / mesa / manta | `Scenario.cpp:535-606` | junto al cerezo (la banca está oculta: `visible = false`) |
| NPC (Mujer) | `Scenario.cpp:608-634` | (-7, 16), escala 0.30 |
| Puente | `Scenario.cpp:636-726` | une A(-27.77, 103.39) y B(-31.11, 176.16) |
| Arena | `Scenario.cpp:728-887` | meseta este, x 55…155, z -150…20 |

### Rotaciones típicas
- **Z-up**: muchos GLB/FBX vienen modelados con Z arriba. Se enderezan con
  `rotX = 90` (cerezo) o `rotX = -90` (banca, arena).
- **Arena**: además se escala con los límites reales del GLB
  (`RAW_MIN_X`, `RAW_MAX_X`, etc.) para que mida 100 × 170.
- **Puente**: se calcula `anguloY` con `atan2(-dz, dx)` y `anguloX` con
  `-atan2(dy, largoHorizontal)` para unir A y B.

---

## 4. Construcción (terreno, edificios y colisiones)

### 4.1 Terreno desde mapa de alturas
Archivo: `Terreno.h`
1. Se lee la imagen `skydome/terreno_arena.png` como bytes (`loadFile`).
2. `UTILITIES_OGL::Plano(...)` genera la malla y desplaza cada vértice en Y
   según el brillo del píxel (mapa de alturas).
3. Se texturiza con `skydome/grass.png`.
4. `PrecalcularPlanos` (Terreno.h:27) guarda el plano de cada triángulo.
5. `Superficie(x, z)` (Terreno.h:149) devuelve la altura exacta:
   ```cpp
   y = (-A*x - C*z - D) / B
   ```
   Se usa para apoyar modelos, para la gravedad y para la cámara.

### 4.2 Gazebo (kiosco)
`Scenario.cpp:392-480`
- El modelo visible es decorativo (`ignoreAABB = true`).
- Se crean **cajas invisibles** con `addCollider`:
  - base sólida,
  - dos rellenos laterales,
  - 5 escalones.
- Cada escalón sube menos que `MAX_STEP_HEIGHT` (1.35), por eso el jugador
  puede entrar caminando.
- Las cajas tienen `visible = false` e `indestructible = true`.

### 4.3 Puente
`Scenario.cpp:636-726`
- El modelo visible también es `ignoreAABB`.
- La colisión son **24 cajas** (`PUENTE_SEGMENTOS = 24`) que siguen el arco:
  ```cpp
  topY = centroY + pendiente*u + HUMP*cos(pi/2 * f)
  ```
- Cada caja se gira con el puente (`anguloY`) y su cara superior es la calzada.

### 4.4 Arena de baloncesto
`Scenario.cpp:728-887`
- Modelo a escala real (100 × 170) sobre la meseta plana.
- `doorClipEnabled` recorta una puerta rectangular en el shader
  (`shaders/models/1.model_material_loading.fsgl:37-41`).
- Paredes perimetrales invisibles, piso transitable y marco de puerta.
- Se guardan `arenaActiva`, `arenaPisoY`, `arenaMinX/MaxX/MinZ/MaxZ`
  (Scenario.h:37-43) para reponer la altura del jugador dentro de la arena
  (`Scenario.cpp:1610-1638`).

### 4.5 Sistema de colisiones
Archivo: `Base/model.cpp`
- `buildKDtree` (línea 486): crea el AABB del modelo.
- `update` (línea 367):
  1. aplica gravedad (`GRAVITY`, `TERMINAL_VELOCITY`),
  2. predice la siguiente posición,
  3. corrige contra la altura del terreno,
  4. recorre los demás modelos y usa `colisionaCon` (SAT, 15 ejes),
  5. si choca, coloca al jugador encima o lo bloquea,
  6. `canStandOn` permite subir escalones (`MAX_STEP_HEIGHT`).
- `ignoreAABB` salta la colisión; `walkeable = false` convierte el objeto en
  pared; `indestructible` evita que se borre al caer encima.

**Frase para el profe:** “La construcción no es solo visual: cada edificio
tiene colisionadores invisibles que reproducen su forma caminable.”

---

## 5. Animaciones

### 5.1 Animación esquelética (protagonista)
Archivos:
- `Base/Animation.cpp` — lee las animaciones del GLB con Assimp.
- `Base/Animator.cpp` — avanza el tiempo y calcula las matrices de huesos.
- `Base/Bone.cpp` — interpola keyframes.
- `Base/model.cpp:163-180` — sube `finalBonesMatrices` al shader.
- `shaders/models/1.model_material_loading.vsgl:99-109` — skinning:
  cada vértice se transforma con hasta 4 huesos y sus pesos.

Flujo:
1. `Scenario::InitGraph` (línea 152) llama a
   `Animation::loadAllAnimations(".../Protagonista.glb", ...)`.
2. Cada animación se guarda en un `Animator` del modelo.
3. `Model::setAnimation(id)` elige la animación:
   - `0` = correr,
   - `1` = esperar,
   - `2` = saltar.
4. `DemoTemplateOGL.cpp:211-220` decide cuál usar según la acción.
5. `Animator::UpdateAnimation` (línea 12) avanza `m_CurrentTime` y llama a
   `CalculateBoneTransform` (línea 29).
6. `animationFrozen = true` congela la animación durante el minijuego.

### 5.2 Animaciones 2D / procedurales
- **BillboardAnimation**: en `Scenario::Render()` (línea 1655) se acumula
  `animacion` y cada ~10 unidades se llama `nextAnimation()`. El temporizador
  existe, pero en esta escena `billBoardAnim` está vacío; se usa sobre todo
  para billboards 2D (`billBoard2D`) y para el HUD.
- **spritesec** (`SpriteSec.h:21`): guarda un `Billboard2D` por frame y cambia
  cuando se acumula `tiempoPorFrame` milisegundos. Está implementado y listo
  para usarse, pero en esta escena `miSpriteAnimado` queda en `NULL`, así que
  no se dibuja; lo que sí se ve son los `BillboardAnimation` y las animaciones
  esqueléticas.
- **Agua**: olas animadas en el vertex shader con el uniform `time`
  (`shaders/water.vsgl`).
- **SkyDome**: giro continuo desde `Scene::update`.
- **Receptores del minijuego**: “pop” de escala en
  `Scenario::updateRhythmHud` (línea 1200).

---

## 6. Líquido (agua)

### Archivos
- `Water.h` — clase `Water : public Terreno`.
- `Scenario.cpp:45-83` — configuración y creación del lago.
- `shaders/water.vsgl` — olas.
- `shaders/water.fsgl` — transparencia y color.

### Cómo funciona
1. **Malla**: reutiliza `Terreno`, por lo que el agua tiene la misma malla y
   mapa de alturas que el suelo, pero con su propia textura
   (`textures/water.bmp`).
2. **Posición y tamaño** (`Scenario.cpp:45-83`):
   - centro: `(-45, 8, 135)`,
   - ancho 90, profundidad 60,
   - nivel `MAR_NIVEL = 8`.
3. **Olas en GPU** (`shaders/water.vsgl:25-32`):
   ```glsl
   float waveFactorX = sin(0.5 * pos.x + 0.1 * time);
   float waveFactorZ = sin(0.5 * pos.z + 0.1 * time);
   pos.y += 0.5 * (waveFactorX + waveFactorZ);
   ```
   `time` se incrementa en `Water::Draw` (Water.h:93-99).
4. **Transparencia** (`Water.h:93-104`):
   ```cpp
   glEnable(GL_BLEND);
   glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
   ```
   El fragment shader devuelve `alpha = 0.8` y un tinte azulado
   (`shaders/water.fsgl`).
5. **Versión CPU**: `Water::reloadData` (Water.h:32) recorre los vértices y usa
   `sinLUT`; está como referencia, pero el dibujo actual usa el shader.

### Cómo cambiarlo
- Más olas: subir `0.5` (amplitud) o `0.1` (velocidad) en `water.vsgl`.
- Más transparente: bajar `0.8` en `water.fsgl`.
- lago más grande: `MAR_ANCHO` y `MAR_PROF` en `Scenario.cpp:55-56`.
- nivel del agua: `MAR_NIVEL` en `Scenario.cpp:57`.

---

## 7. Navegación (movimiento, cámara y colisiones)

### Archivos
- `InputDevices/KeyboardInput.cpp:60` — `KeysEvents` traduce teclas a acciones.
- `DemoTemplateOGL.cpp:196` — `checkInput` aplica el movimiento.
- `Base/model.cpp:367` — gravedad y colisiones.
- `Base/camera.h` — cámara orbital / primera persona.

### Controles reales del código

| Tecla | Acción |
|---|---|
| W / S | avanzar / retroceder |
| A / D | girar a la izquierda / derecha |
| Ctrl + A / D | desplazamiento lateral (strafe) |
| Espacio | saltar (fuerza inicial 20) |
| P | alternar primera / tercera persona |
| C | mostrar/ocultar hitboxes y estadísticas |
| H | interactuar (entrar/salir del minijuego) |
| Clic izquierdo + mover ratón | orbitar cámara |
| Clic derecho + mover ratón | inclinar cámara |
| Rueda | zoom del personaje |
| V + rueda | zoom de la perspectiva |
| A, S, K, L | notas del minijuego (solo en modo ritmo) |

### Movimiento
> En este proyecto la navegación es **directa** (input + colisiones). No se usa
> NavMesh ni búsqueda de caminos; el jugador se mueve con WASD y el motor
> resuelve los choques contra los AABB.

En `checkInput` (DemoTemplateOGL.cpp:196):
```cpp
pos.x += advance * (3 * dt/100) * sin(radians(rotY));
pos.z += advance * (3 * dt/100) * cos(radians(rotY));
```
- La dirección depende de `rotY` (giro del personaje).
- El salto reparte la fuerza vertical `jump` entre frames.
- La cámara se actualiza con `CamaraUpdate(rotY, translate)`.

### Colisiones
- El jugador es el único modelo con gravedad (`isPrincipal` en `Scene.h:63`).
- La altura del suelo sale de `Terreno::Superficie`.
- `Model::update` prueba la posición siguiente, la anterior y la actual hasta
  encontrar una que no penetre el AABB.
- `canStandOn` permite subir escalones; `walkeable = false` bloquea el paso.

---

## 8. Evento climático

El evento implementado es el **cambio de cielo (atardecer → noche)** al entrar
al minijuego, más el giro continuo del skydome.

- Cielo de día: `Scenario.cpp:68`.
- Cielo nocturno: `Scenario.cpp:69`.
- Selección: `Scenario.cpp:1664-1668` (`if (rhythmMode) skyNight->Draw()`).
- Giro: `Base/Scene.h:50-53`.
- Iluminación: `SkyDome::prepShader` (SkyDome.h:88) fija luz ambiental/difusa;
  el agua y los modelos usan sus propios shaders.

Si el profesor pide “lluvia” o “nieve”, se puede ampliar con:
1. un `std::vector<Billboard2D*>` de gotas,
2. posiciones aleatorias,
3. actualización por frame (caída + reinicio arriba),
4. dibujo con `setDepthTest(false)`.
No está implementado; lo que sí existe es el cambio día/noche.

---

## 9. Jugabilidad (minijuego de ritmo)

### 9.1 Entrada y salida
- `jugadorCercaNPC` (Scenario.cpp:990): distancia ≤ 12 unidades en XZ.
- `interact` (Scenario.cpp:1003): H entra o sale.
- `enterRhythm` (Scenario.cpp:1017):
  - guarda posición/rotación/cámara del jugador,
  - inicializa `AudioManager` y carga `fnf/audio.mp3` + efectos,
  - lee `fnf/hyper.osu`,
  - congela animaciones,
  - coloca jugador y NPC frente a frente,
  - activa `rhythmMode`, reproduce la canción y actualiza el HUD.
- `exitRhythm` (Scenario.cpp:1078): restaura todo.

### 9.2 Chart (.osu)
`loadChart` (Scenario.cpp:1241):
- busca la sección `[HitObjects]`,
- cada línea es `x,y,tiempo,tipo,sonido,parámetros`,
- carril: `lane = x * 4 / 512`,
- nota larga si `type & 128`,
- `endMs` sale del parámetro después de `:`.

### 9.3 Notas y juicio
- `updateNotes` (Scenario.cpp:1522):
  - crea la nota cuando entra en pantalla (`spawnLead`),
  - posición: `y = receptorY - (tiempoNota - tiempoCancion) * 0.45`,
  - si pasa la ventana, `registerMiss`.
- `handleRhythmInput` (Scenario.cpp:1396): teclas A/S/K/L; detecta pulsación
  con `KEYS` y `KEYS_PRESSED`.
- `judgeHit` (Scenario.cpp:1427):
  - SICK ≤ 45 ms → 350 puntos, +2.0 vida,
  - GOOD ≤ 90 ms → 200 puntos, +1.5 vida,
  - BAD ≤ 145 ms → 100 puntos, +0.5 vida,
  - actualiza combo, rating y sonido.
- `registerMiss` (Scenario.cpp:1492): combo = 0, vida −6, sonido de fallo.
- `finishRhythm` (Scenario.cpp:1588): victoria al terminar la canción;
  derrota si la vida llega a 0. El mensaje dura 2.5 s y luego sale solo.

### 9.4 HUD
`initRhythmHud` (Scenario.cpp:909) crea:
- 4 receptores (flechas grises),
- pools de 48 cabezas y 48 colas por carril,
- barra de vida e icono,
- playfield negro,
- textos de score, combo, salida, título, rating y resultado.

El dibujo está en `Scenario::Render()` (línea 1710):
1. playfield,
2. receptores,
3. notas (cola y cabeza),
4. barra, icono, textos.

### 9.5 Puntuación y estado
Variables en `Scenario.h:103-115`:
- `rhythmHealth` empieza en 50,
- `rhythmScoreVal`, `rhythmComboVal`,
- `rhythmOver`, `rhythmWin`.

---

## 10. Guion corto para exponer (orden sugerido)

1. **Presentación (30 s):** “Es un nivel 3D en OpenGL con un protagonista,
   un mapa con cerezo, parque, gazebo, puente, lago y una arena; además tiene
   un minijuego de ritmo.”
2. **Clases (1 min):** mostrar el diagrama y decir que `Scenario` hereda de
   `Scene`, y que `SkyDome`, `Terreno` y `Water` heredan de `Model`.
3. **Skydome (1 min):** media esfera 32×32 radio 20, textura equirectangular, se
   dibuja sin profundidad y sigue a la cámara.
4. **Modelos (1 min):** Assimp carga GLB/FBX/OBJ; se colocan con
   `setTranslate/setScale/setRot`; `clone()` reutiliza recursos.
5. **Construcción (1 min):** terreno desde mapa de alturas; gazebo con
   escalones invisibles; puente con 24 cajas; arena con paredes y puerta
   recortada en el shader.
6. **Animaciones (1 min):** animación esquelética con huesos y
   `finalBonesMatrices`; 0 correr, 1 esperar, 2 saltar.
7. **Líquido (1 min):** `Water` hereda de `Terreno`; olas con dos senos en el
   vertex shader; alpha 0.8 y tinte azul.
8. **Navegación (1 min):** WASD, salto, cámara, gravedad y colisiones AABB/SAT.
9. **Evento climático (30 s):** cambio de skydome a noche al entrar al
   minijuego y giro del cielo.
10. **Jugabilidad (2 min):** NPC → H → chart .osu → notas → juicio → vida,
    score y combo → victoria/derrota.
11. **Cierre (20 s):** “Todo está separado en clases; para cambiar el nivel
    solo se modifica `Scenario::InitGraph`.”

---

## 11. Posibles preguntas del profesor

**¿Por qué el skydome es una esfera y no un cubo?**
Porque una esfera con textura equirectangular evita las costuras de un cubo y
es más sencilla de generar con `UTILITIES_OGL::Esfera`.

**¿Por qué se dibuja sin depth test?**
Para que siempre quede detrás de todo; se dibuja primero y no escribe en el
zbuffer.

**¿Cómo se que el jugador está sobre el terreno?**
`Terreno::Superficie(x, z)` calcula la altura del triángulo y `Model::update`
la usa como límite de gravedad.

**¿Por qué hay colisionadores invisibles?**
Porque el AABB de un modelo completo (por ejemplo el gazebo con cúpula) es
demasiado grande. Las cajas invisibles reproducen solo las partes caminables.

**¿Cómo se sube al gazebo?**
Con cinco escalones invisibles; cada uno sube menos que `MAX_STEP_HEIGHT`
(1.35), así `canStandOn` permite el paso.

**¿Cómo se abre la puerta de la arena?**
El shader de modelos recibe `doorClipEnabled`, `doorClipMin` y `doorClipMax`;
si el fragmento cae dentro de esa caja, se descarta (`discard`).

**¿Cómo se anima el protagonista?**
Assimp lee los keyframes; `Animator` calcula la matriz de cada hueso y el
vertex shader aplica skinning con hasta 4 huesos por vértice.

**¿Cómo se mueve el agua?**
En el vertex shader con `sin(0.5*x + 0.1*time) + sin(0.5*z + 0.1*time)`.

**¿Cómo se sincroniza el minijuego con la música?**
`AudioManager::songPositionMs()` da el tiempo real de la canción y las notas se
posicionan con `(tiempoNota - tiempoCancion) * velocidad`.

**¿Qué pasa si el jugador falla?**
`registerMiss` rompe el combo, resta 6 de vida y reproduce un sonido. Si la
vida llega a 0, `finishRhythm(false)` muestra “GAME OVER”.

**¿Se puede cambiar la canción?**
Sí: reemplazar `fnf/audio.mp3` y `fnf/hyper.osu` manteniendo el formato
osu!mania 4K.

---

## 12. Tabla rápida “dónde está cada cosa”

| Tema | Archivo principal | Línea aproximada |
|---|---|---|
| Clase del nivel | `Scenario.h` | 21 |
| Carga de toda la escena | `Scenario.cpp` (`InitGraph`) | 39 |
| Skydome (clase) | `SkyDome.h` | 18 |
| Creación del cielo | `Scenario.cpp` | 68–69 |
| Terreno (clase) | `Terreno.h` | 11 |
| Altura del terreno | `Terreno.h` (`Superficie`) | 149 |
| Agua (clase) | `Water.h` | 21 |
| Olas (shader) | `shaders/water.vsgl` | 25 |
| Transparencia del agua | `shaders/water.fsgl` | 13 |
| Modelos (carga) | `Base/model.cpp` | 545 |
| Colisiones | `Base/model.cpp` (`update`) | 367 |
| Animación esquelética | `Base/Animation.cpp` / `Animator.cpp` | 8 / 12 |
| Movimiento y cámara | `DemoTemplateOGL.cpp` (`checkInput`) | 196 |
| Teclas | `InputDevices/KeyboardInput.cpp` | 60 |
| Bucle principal | `DemoTemplateOGL.cpp` | 148 |
| Minijuego: HUD | `Scenario.cpp` (`initRhythmHud`) | 909 |
| Minijuego: entrada | `Scenario.cpp` (`enterRhythm`) | 1017 |
| Minijuego: chart | `Scenario.cpp` (`loadChart`) | 1241 |
| Minijuego: juicio | `Scenario.cpp` (`judgeHit`) | 1427 |
| Minijuego: notas | `Scenario.cpp` (`updateNotes`) | 1522 |
| Minijuego: fin | `Scenario.cpp` (`finishRhythm`) | 1588 |
| Update del nivel | `Scenario.cpp` | 1610 |
| Render del nivel | `Scenario.cpp` | 1649 |

---

## 13. Cambios rápidos para demostrar en clase

| Quiero… | Cambiar en |
|---|---|
| Otra textura de cielo | `Scenario.cpp:68-69` |
| Cielo más grande | radio `20` en `Scenario.cpp:68-69` |
| Giro del cielo más rápido | `1.5` en `Base/Scene.h:50` |
| Olas más altas | `0.5` en `shaders/water.vsgl:32` |
| Agua más transparente | `0.8` en `shaders/water.fsgl:21` |
| Lago más grande | `MAR_ANCHO`, `MAR_PROF` en `Scenario.cpp:55-56` |
| Más notas por carril | `RHYTHM_POOL_PER_LANE` en `Scenario.cpp:20` |
| Ventana de acierto más fácil | `RHYTHM_BAD_WINDOW` en `Scenario.cpp:23` |
| Más vida al acertar | `hp` en `Scenario.cpp:1456-1458` |
| Otra canción | `fnf/audio.mp3` + `fnf/hyper.osu` |
| Otra posición inicial | `translate` en `DemoTemplateOGL.cpp:117` |

---

## 14. Resumen de una frase por tema

- **Skydome:** media esfera texturizada que sigue a la cámara y se dibuja al fondo.
- **Modelos:** se cargan con Assimp y se colocan con translate/scale/rotate.
- **Construcción:** terreno por heightmap y edificios con colisionadores
  invisibles.
- **Animaciones:** huesos y keyframes para el personaje; billboards y shaders
  para el resto.
- **Líquido:** malla de terreno + olas en el vertex shader + alpha blending.
- **Navegación:** WASD, salto, cámara orbital y colisiones AABB/SAT.
- **Clases:** `Scene → Scenario`, `Model → SkyDome/Terreno/Water`.
- **Evento climático:** cambio de atardecer a noche al entrar al minijuego.
- **Jugabilidad:** NPC + H, chart .osu, notas A/S/K/L, vida, score y combo.
