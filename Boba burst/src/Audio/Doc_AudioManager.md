# AudioManager — Boba Burst

## 1. Présentation

L'`AudioManager` centralise la gestion audio de Boba Burst. Il utilise la bibliothèque **miniaudio** et permet de :

- précharger, jouer, arrêter et libérer des effets sonores ;
- jouer une musique, avec ou sans boucle ;
- régler indépendamment les volumes général, musical, des effets sonores et de l'interface.

L'`AudioManager` est un **Singleton** : une seule instance est partagée par l'ensemble du jeu. Il n'est pas nécessaire de manipuler directement les objets miniaudio depuis le gameplay.

## 2. Accéder à l'AudioManager

Inclure le header `AudioManager.h` (adapter le chemin d'inclusion selon le fichier).

```cpp
#include "AudioManager.h"

// Récupérer une référence vers l'instance unique
auto& audio = AudioManager::GetInstance();
```

Il est également possible de conserver une référence en tant qu'attribut de la classe `Game` :

```cpp
// Game.h — dans la classe Game
AudioManager& m_audioManager = AudioManager::GetInstance();
```

La référence ne crée pas de nouvel AudioManager et ne doit pas être libérée avec `delete`.

## 3. Organisation des sons

| Catégorie | Utilisation | Exemples |
| --- | --- | --- |
| `SoundCategory::SFX` | Effets sonores du gameplay (catégorie par défaut) | Collision, boost, bonus |
| `SoundCategory::UI` | Sons de l'interface | Clic, navigation dans les menus |
| Music | Musique, gérée séparément via `PlayMusic()` | Menu principal, course |

Les effets sonores sont préchargés en mémoire (décodage complet) et associés à un identifiant unique. Les musiques sont lues progressivement (*streaming*) afin de limiter la consommation de RAM.

Exemple d'arborescence des assets :

```text
assets/
└── audio/
    ├── collision.wav
    ├── boost.wav
    ├── click.wav
    └── music/
        └── Full_Moon_Full_Life.mp3
```

> Les chemins relatifs sont interprétés à partir du répertoire de travail de l'exécutable, et non du fichier source C++. Les chemins des exemples correspondent à la configuration utilisée lors des tests ; les adapter si nécessaire.

## 4. Prise en main rapide

### Initialisation — `Game::Initialize()`

Initialiser le moteur audio, précharger les effets sonores, puis régler les volumes. Ces opérations doivent être effectuées une seule fois au démarrage, et non à chaque frame.

```cpp
if (!m_audioManager.Initialize()) {
    Logger::Err("Failed to initialize AudioManager.");
    return false;
}

if (!m_audioManager.LoadSound("collision", "../../assets/audio/collision.wav") ||
    !m_audioManager.LoadSound("boost", "../../assets/audio/boost.wav") ||
    !m_audioManager.LoadSound("click", "../../assets/audio/click.wav",
                              AudioManager::SoundCategory::UI)) {
    Logger::Err("Failed to load audio assets.");
    m_audioManager.Shutdown();
    return false;
}

m_audioManager.SetMasterVolume(0.8f);
m_audioManager.SetMusicVolume(0.5f);
m_audioManager.SetSFXVolume(1.0f);
m_audioManager.SetUIVolume(0.7f);
```

Cet exemple adopte une politique stricte : un échec audio interrompt l'initialisation du jeu. Le code appelant doit aussi nettoyer les autres systèmes déjà initialisés (Vulkan, GLFW, etc.). Une politique alternative consiste à continuer sans audio.

### Pendant le jeu

```cpp
// À l'entrée dans un état de jeu : démarrer la musique une fois
if (!m_audioManager.PlayMusic(
        "../../assets/audio/music/Full_Moon_Full_Life.mp3", true)) {
    Logger::Err("Failed to play music.");
}

// À la réception d'un événement de collision
m_audioManager.PlayASound("collision");

// À la récupération d'un boost
m_audioManager.PlayASound("boost");

// Lors d'un clic sur un bouton du menu
m_audioManager.PlayASound("click");
```

Ces appels illustrent des événements distincts : ils ne doivent pas être exécutés en bloc à chaque frame. Vérifier les retours de `PlayASound()` et `PlayMusic()` lorsque l'échec doit être signalé ou traité.

### Fermeture — `Game::Destroy()`

```cpp
m_audioManager.Shutdown();
```

Arrêter l'audio avant la fermeture du Logger et après avoir arrêté les systèmes susceptibles de déclencher de nouveaux sons. Le destructeur du Singleton appelle également `Shutdown()` ; la clause de garde empêche une double désinitialisation.

## 5. Référence de l'API

### 5.1. Cycle de vie

#### `bool Initialize();`

Initialise le moteur miniaudio et les groupes audio.

- Retour : `true` si le système est opérationnel, `false` en cas d'échec.
- Si le moteur est déjà initialisé, retourne `true` sans le réinitialiser.
- En cas d'échec partiel, les ressources déjà initialisées sont libérées (*rollback*).

#### `void Shutdown();`

Désinitialise la musique, les effets sonores, les groupes puis le moteur audio. L'instance du Singleton existe toujours après cet appel, mais n'est plus opérationnelle.

- Sans effet si le moteur n'est pas initialisé.
- Pour réutiliser le système après un arrêt, appeler `Initialize()` puis recharger les sons et reconfigurer les volumes.

### 5.2. Effets sonores

#### `bool LoadSound(const std::string& id, const std::string& pathfile, SoundCategory category = SoundCategory::SFX);`

Précharge un son et l'enregistre dans la collection des effets sonores.

| Paramètre | Description |
| --- | --- |
| `id` | Identifiant unique choisi par le développeur. |
| `pathfile` | Chemin du fichier audio. |
| `category` | `SFX` (par défaut) ou `UI`. |

Retourne `true` si le chargement réussit, `false` si le moteur n'est pas initialisé, si l'identifiant est déjà utilisé ou si le chargement échoue.

```cpp
audio.LoadSound("boost", "../../assets/audio/boost.wav");
audio.LoadSound("click", "../../assets/audio/click.wav",
                AudioManager::SoundCategory::UI);
```

#### `bool PlayASound(const std::string& id);`

Joue un effet sonore préchargé depuis le début. L'identifiant doit correspondre à celui fourni à `LoadSound()`.

- Retour : `true` si le démarrage réussit, `false` en cas d'échec.
- Si le même son est déjà joué, il est redémarré depuis le début dans le prototype actuel.
- La lecture ne bloque pas la boucle du jeu jusqu'à la fin du son.

```cpp
audio.PlayASound("boost");
```

#### `bool StopSound(const std::string& id);`

Arrête la lecture d'un effet sonore sans le décharger de la mémoire. Retourne `true` si l'opération réussit, `false` si l'identifiant est absent, le moteur indisponible ou l'arrêt échoue.

```cpp
audio.StopSound("boost");
```

#### `void UnloadSound(const std::string& id);`

Libère les ressources associées à un son et supprime son identifiant de la collection. Le son devra être chargé de nouveau avant de pouvoir être joué. Sans effet si l'identifiant est introuvable.

```cpp
audio.UnloadSound("boost");
```

**Différence importante :** `StopSound()` interrompt la lecture mais conserve le son ; `UnloadSound()` libère ses ressources.

### 5.3. Musique

#### `bool PlayMusic(const std::string& pathfile, bool loop = true);`

Charge une musique en streaming et lance sa lecture. Contrairement aux effets sonores, aucun identifiant ni appel préalable à `LoadSound()` n'est nécessaire.

| Paramètre | Description |
| --- | --- |
| `pathfile` | Chemin du fichier musical. |
| `loop` | `true` pour répéter la musique (par défaut), `false` pour une lecture unique. |

Retourne `true` si la musique est démarrée, `false` en cas d'échec. Une nouvelle demande remplace la musique précédente, même si le nouveau chargement échoue.

```cpp
// Lecture en boucle
audio.PlayMusic("../../assets/audio/music/Full_Moon_Full_Life.mp3");

// Lecture unique (exemple : musique de victoire)
audio.PlayMusic("../../assets/audio/music/victory.mp3", false);
```

#### `void StopMusic();`

Arrête la musique actuelle et libère ses ressources de lecture. Sans effet si aucune musique n'est chargée. Pour rejouer la musique, appeler `PlayMusic()`.

```cpp
audio.StopMusic();
```

### 5.4. Volumes

Toutes les méthodes de réglage prennent un coefficient `float` compris entre `0.0f` et `1.0f`. Le prototype borne les valeurs à cet intervalle et ignore ces appels lorsque le moteur n'est pas initialisé.

| Méthode | Effet |
| --- | --- |
| `void SetMasterVolume(float volume);` | Volume général de tous les sons. |
| `void SetMusicVolume(float volume);` | Volume des musiques. |
| `void SetSFXVolume(float volume);` | Volume des effets sonores du gameplay. |
| `void SetUIVolume(float volume);` | Volume des sons de l'interface. |

```cpp
audio.SetMasterVolume(0.8f); // 80 %
audio.SetMusicVolume(0.5f);  // 50 %
audio.SetSFXVolume(1.0f);    // 100 %
audio.SetUIVolume(0.0f);     // Interface muette
```

Les coefficients se multiplient : avec un volume général de `0.8f` et un volume musical de `0.5f`, le gain musical résultant est de `0.4f` (40 % de l'amplitude d'origine, pas nécessairement 40 % du volume perçu).

Pour convertir un curseur d'interface de 0 à 100 en coefficient :

```cpp
audio.SetMusicVolume(static_cast<float>(sliderValue) / 100.0f);
```

## 6. Bonnes pratiques d'intégration

- Précharger les effets avant le début de la partie ; ne pas appeler `LoadSound()` à chaque utilisation.
- Choisir des identifiants stables et uniques (`collision`, `boost`, `click`, etc.).
- Déclencher les sons sur des événements : nouvel appui, début de collision, récupération d'un bonus, changement de menu.
- Ne pas appeler `PlayMusic()` à chaque frame : cela rechargerait et redémarrerait la musique.
- Appeler le manager depuis le thread principal du jeu. Pour les callbacks Jolt potentiellement exécutés sur un autre thread, transmettre un événement au thread de jeu avant de jouer le son.
- Vérifier les booléens renvoyés par les méthodes, notamment lors de l'initialisation et du chargement des assets.
- Utiliser `Shutdown()` à la fermeture pour libérer les ressources, pas `delete` sur le Singleton.

## 7. Limites du prototype actuel

- Une seule musique à la fois ; pas de fondu entre les pistes.
- Plusieurs effets différents peuvent jouer simultanément, mais un même identifiant correspond à une seule instance de lecture : un nouvel appel redémarre cet effet.
- Pas de spatialisation 3D ni de garantie de sécurité pour des appels concurrents au manager.
- Les volumes ne sont pas sauvegardés entre deux lancements du jeu.

---

Référence technique : [Manuel officiel de miniaudio](https://miniaud.io/docs/manual/).


