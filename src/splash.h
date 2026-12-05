#ifndef SPLASH_H
#define SPLASH_H
#include "sdl.h"
#include "font.h"

/* Écran de démarrage : affiché dès que le moteur de rendu existe, pendant les chargements du lancement (polices,
   images, liste des cartes, sons), qui laissaient l'écran noir plusieurs secondes sur Vita. La ville mauve de l'écran titre
   (assets/ui/city_title.jpg), le nom du jeu dès que les polices sont là et une fine barre menthe à la place de
   « Press to start » ; l'écran titre prend ensuite le relais à l'identique. */
typedef struct {
    SDL_Texture *image;   /* NULL si l'image manque : la barre s'affiche seule sur fond uni */
    const Font *font;     /* renseignée dès que les polices sont chargées : logo et libellé s'ajoutent */
} Splash;

void splash_init(Splash *s, SDL_Renderer *r);
/* Dessine l'écran avec la barre remplie à `progress` (0..1) et l'affiche tout de suite */
void splash_show(const Splash *s, SDL_Renderer *r, float progress);
/* Même chose avec une ligne de texte au-dessus de la barre (ex. « IMPORTING MAPS 1 / 3 ») */
void splash_show_label(const Splash *s, SDL_Renderer *r, float progress, const Font *font, const char *label);
void splash_shutdown(Splash *s);

#endif
