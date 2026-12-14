// ======================================================
// UI FONT - Implémentation CPP
// ======================================================
// Permet de charger une police en mémoire via Load() et d'accéder à l'ensemble de ses glyphes via l'unordered map
//

#include "UIFont.h"
#include <fstream>          // Ouverture de fichier
#include <sstream>          // Permet de découper la ligne lue et de récupérer les infos
#include <iostream>

#include <stdexcept>


// Je veux que la fonction ne soit accessible que dans le fichier cpp ici
// Fonction utilitaire pour lecture fichier FNT
namespace
{
    
    // ==================================================
    // ReadIntField
    // ==================================================
    // Recherche un champ numérique dans une ligne du FNT
    //
    // Exemple : "char id=65 x=10 width=30"
    // Si field vaut "width", result recevra 30
    //
    // Paramètres :
    // - line   : ligne du fichier à analyser
    // - field  : nom du champ recherché
    // - result : variable à modifier par référence
    //
    // Retour :
    // - true  : champ trouvé et correctement converti
    // - false : champ absent ou valeur invalide
    // ==================================================
    bool ReadIntField(
        const std::string& line,
        const std::string& field,
        int& result)
        {
            std::istringstream stream(line);
            std::string token;
            
            // Parcourir les mots de la ligne un par un (découpé via les espaces)
            while (stream >> token)
            {
                // Rechercher le séparateur.
                size_t pos = token.find('=');
                
                if (pos == std::string::npos)
                continue;
                
                // Séparer la clé et la valeur
                std::string key = token.substr(0, pos);
                
                // Si la clé est ce que je cherche dans la ligne, on découpe et récupère les valeurs
                if (key == field)
                {
                    std::string value = token.substr(pos + 1);
                    
                    try
                    {
                        size_t consumed{};
                        int number = std::stoi(value, &consumed);
                        
                        if (consumed != value.size())
                        return false;
                        
                        result = number;
                        return true;
                    }
                    catch (const std::logic_error&)
                    {
                        return false;
                    }
                }
            }
            
            // Champ introuvable
            return false;
        }
    }
    
    
    
    
    // ======================================================
    // GetGlyph
    // ======================================================
    // Recherche les informations graphiques et typographiques
    // d'un caractère à partir de son identifiant
    //
    // Retourner le pointeur vers le glyphe correspondant à son ID (on utilisera son code ASCII)
    //
    // Retourne nullptr si le caractère n'existe pas
    // ======================================================
    const Glyph* UIFont::GetGlyph(uint32_t id) const {
        
        // On cherche le glyphe p/r à sa clé
        auto it = m_glyphs.find(id);
        
        // S'il n'existe pas, on renvoie une adresse nulle
        if(it==m_glyphs.end()){
            return nullptr;
        }
        
        // S'il existe, on renvoie l'adresse du glyphe
        return &(it->second);
        
    }
    
    
    
    
    // Charger un ficher FNT, préparer les glyphes avec leurs infos et associer un ID à la texture chargée
    
    // ======================================================
    // Load
    // ======================================================
    // Charge les métadonnées d'une police bitmap depuis
    // un fichier FNT au format texte.
    //
    // Récupère :
    // - Les dimensions de l'atlas PNG
    // - La taille de référence de la police
    // - La hauteur d'une ligne de texte
    // - Les informations de chaque glyphe
    //
    // Stocke les glyphes dans une unordered_map afin de
    // permettre leur recherche rapide lors du rendu
    //
    // Associe la police à une texture gérée par UIRenderer
    //
    // Attention : cette fonction ne charge pas le PNG
    // sur le GPU. Elle charge uniquement ses métadonnées
    //
    // Retour : true si le chargement a réussi
    // ======================================================
    bool UIFont::Load(const std::string& fntPath, const std::string& textureId)
    {
        
        // Etape 0 : Ouvrir le fichier en lecture
        std::ifstream file(fntPath);   
        
        // Vérifier que l'ouverture s'est bien faite
        if(!file){
            std::cerr << "Impossible d'ouvrir : " << fntPath << '\n';
            return false;
        }
        
        // Etape 1 : Lire fichier ligne par ligne et récupérer les infos
        
        // Déclarer éléments qui vont servir au parsing
        int nb_glyph_attendu{};
        std::string current_line;
        std::string line_type;
        
        // Lecture ligne par ligne
        while(getline(file,current_line)){
            
            // Ligne du fichier à parser pour récupérer les infos
            std::istringstream stream(current_line);


            // PRINT DEBUG DE LA LIGNE DU FICHIER OK -------------------------
            std::cout << current_line << '\n';
            
            // Extraire premier mot pour savoir le type d'infos contenu dans la ligne
            // stream>>line_type;

            // PRINT DEBUG TYPE DE LA LIGNE OK -------------------------
            std::cout << "LINE_TYPE " << line_type << '\n';
            
            // Extraire premier mot pour savoir le type d'infos contenu dans la ligne
            // Ignorer ligne vide ou ligne avec infos kerning
            if (!(stream >> line_type) || line_type == "kernings" || line_type == "kerning"){
                std::cout << "PASS\n";
                continue;
            }
            
            
            // Premier cas : informations sur la police
            if(line_type == "info"){
                
                std::cout << "Entree INFO\n"; 

                if (!ReadIntField(current_line, "size", m_baseFontSize))
                {
                    return false;
                }
                
                ///
                std::cout << "Taille police chargee " << m_baseFontSize; 
            }
            
            // Deuxième cas : Informations de l'atlas
            else if (line_type == "common"){
                
                std::cout << "Entree COMMON\n";

                // Met direct les valeurs dans les membres de la classe
                if (!ReadIntField(current_line, "scaleW", m_atlasWidth) ||
                !ReadIntField(current_line, "scaleH", m_atlasHeight) ||
                !ReadIntField(current_line, "lineHeight", m_lineHeight))
                {
                    return false;
                }

                // Police que sur une seule page gérée, on fait la vérification
                int pages{};

                if (!ReadIntField(current_line, "pages", pages) || pages != 1)
                {
                    return false;
                }
            }
            
            // Troisième cas : Connaître nb de glyphes total
            else if (line_type == "chars")
            {
                std::cout << "Entree CHARS\n";

                // Récupérer le nombre de glyphes attendu
                // afin de vérifier le chargement final.
                if (!ReadIntField(
                    current_line,
                    "count",
                    nb_glyph_attendu) ||
                    nb_glyph_attendu <= 0)
                    {
                        return false;
                    }

                    // Réserve place unordered map
                    m_glyphs.reserve(nb_glyph_attendu);
            }
                
                // Quatrième cas :La ligne représente un glyphe
                else if (line_type == "char"){
                    
                    std::cout << "Entree CHAR\n";
                    
                    Glyph glyph{};
                    int id{}; 
                    
                    // Récupérer l'ID du glyphe
                    if (!ReadIntField(current_line, "id", id) || id < 0){
                        return false;
                    }
                    
                    glyph.id = static_cast<uint32_t>(id);
                    
                    // Récupérer x et y 
                    if(!ReadIntField(current_line, "x", glyph.x) ||
                    !ReadIntField(current_line, "y", glyph.y)){
                        return false;
                    }
                    
                    // Récupérer width & height
                    if(!ReadIntField(current_line, "width", glyph.width) || 
                    !ReadIntField(current_line, "height", glyph.height)){
                        return false;
                    }
                    
                    // Récupérer xoffset et yoffset
                    if(!ReadIntField(current_line, "xoffset", glyph.xOffset) ||
                    !ReadIntField(current_line, "yoffset", glyph.yOffset)){
                        return false;
                    }
                    
                    // Récupérer xadvance
                    if(!ReadIntField(current_line, "xadvance", glyph.xAdvance)){
                        return false;
                    }
                    
                    
                    // Vérifier que le glyphe appartient à la page 0
                    int page{};
                    
                    if (!ReadIntField(current_line, "page", page) || page != 0)
                    {
                        return false;
                    }
                    
                    // Insérer le glyphe dans la map
                    // Clé    : identifiant du caractère
                    // Valeur : informations du glyphe
                    // Check si insertion a réussi
                    if(!m_glyphs.emplace(glyph.id, glyph).second)
                    return false;
                }
            }
            
            
            // Etape 2 : Vérifier que les infos chargées sont bonnes
            if (m_baseFontSize <= 0 ||
                m_atlasWidth <= 0 ||
                m_atlasHeight <= 0 ||
                m_lineHeight <= 0 ||
                nb_glyph_attendu <= 0 ||
                m_glyphs.size() != static_cast<size_t>(nb_glyph_attendu))
                {
                    std::cout << "basefontsize : " << m_baseFontSize << '\n';
                    std::cout << "m_atlasWidth : " << m_atlasWidth << '\n';
                    std::cout << "m_atlasHeight : " << m_atlasHeight << '\n';
                    std::cout << "m_lineHeight : " << m_lineHeight << '\n';
                    std::cout << "nb_glyph_attendu : " << nb_glyph_attendu << '\n';
                    std::cout << "m_glyphs.size() : " << m_glyphs.size() << '\n';
                    std::cerr << "Donnees FNT invalides.\n";
                    return false;
                }
                
                
                // Etape 3 : Associer métadonnées de la ffont à l'identifiant son atlas dans le gestionnaire de textures
                m_textureId = textureId;
                
                // Petit message debug pour s'assurer du chargement
                std::cout << "Police chargee : " << m_textureId << " (" << m_glyphs.size() << " glyphes)\n"; 
                
                return true;
                
            }