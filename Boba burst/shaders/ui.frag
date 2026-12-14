#version 450

// =====================================================
// FRAGMENT SHADER UI - BOBA BURST
// Objectif : colorier le texte / les rectangles de l'UI dessinés
// =====================================================

// Entrée : UV coordinates du rectangle
layout(location = 0) in vec2 UVcoords;

// Entree : Push constant des infos
layout(push_constant) uniform UIParams
{
    float halfWidth;  // Demi-largeur NDC
    float halfHeight; // Demi-hauteur NDC
    float translateX; // Translation en X du sommet
    float translateY; // Translation en Y du sommet

    // Coordonnées de texture qui représentent la portion qui va être échantillonnée    
    float uMin;
    float vMin;
    float uMax;
    float vMax;

    // Couleur (on doit l'écrire même si on ne s'en sert pas)
    float red;
    float green;
    float blue;
    float alpha;    
} uiParams;


// Sortie : couleur du pixel 
layout(location = 0) out vec4 outColor;

// Texture accessible via le descriptor set 0 au binding 0
layout(binding = 0, set = 0) uniform sampler2D uiTexture;

void main() {

	// Récupérer couleur du pixel dans la texture
	// texture() récupère couleur du PNG charge aux coordonnees UVcoords
	vec4 textureColor = texture(uiTexture, UVcoords); 

	// Couleur personnalisée de l'UI
	// Couleur passée en paramètre (blanc par défaut)
	vec4 paramColor = vec4(uiParams.red, uiParams.green, uiParams.blue, uiParams.alpha);

	// Couleur du fragment finale
	outColor = paramColor * textureColor; 

}
