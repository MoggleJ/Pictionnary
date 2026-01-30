/* 
GROUPE : B01 
NOMS : BARBIER Jade et LABBE Emmy
DATE : 17/05/24

Projet : Art Attack 

DESCRIPTION DU PROJET : 
  Réalisation d'un pictionary ponnecté, un jeu de dessin interactif :
    - l'animateur choisi une image et envoie son nom par bluetooth à l'HC05
    - Le tableau dessine cette image, située sur une carte SD.
    - Deux joueurs joueurs ou deux équipes s'affrontent pour deviner en premier, en se servant 
      de deux boutons d'arcade pour formuler leur réponse.
    - L'administrateur contrôle le jeu en envoyant des commandes par Bluetooth, et valide ou non les réponses
*/


//Importation des bibliothèques
#include <SD.h>
#include <SPI.h>
#include <SoftwareSerial.h>

// Définition des broches pour le moteur droit
#define MoteurD_IN1 62
#define MoteurD_IN2 63
#define MoteurD_IN3 64
#define MoteurD_IN4 65

// Définition des broches pour le moteur gauche
#define MoteurG_IN1 54
#define MoteurG_IN2 55
#define MoteurG_IN3 56
#define MoteurG_IN4 57

// Définition de la broche pour le servo
#define servoPin 9

// Définition des broches pour les buzzers
#define buzzer1_led 13
#define buzzer1_bouton 12
#define buzzer2_led 43
#define buzzer2_bouton 45

Sd2Card card; // Déclaration de l'objet pour la carte SD
SoftwareSerial HC05(15, 14);// Déclaration de l'objet pour l'HC05'

//Initialisation des états des commandes
bool stopActionne = 0;
bool etalonnageActionne = 0;

//Initialisation de l'état des buzzer
bool EtatBuzzer1 = HIGH;  
bool dernierEtat_bouton1 = LOW;
bool EtatBuzzer2 = HIGH;  
bool dernierEtat_bouton2 = LOW; 


void setup() {

  //On fixe la vitesse (taux de baud) à 9600 pour la communication en série :
  HC05.begin(9600);

  // Configuration de la broche du servo en sortie et élèvement du crayon
  pinMode(servoPin,OUTPUT);
  digitalWrite(servoPin, HIGH);
  delayMicroseconds(2000); // Durée de l'impulsion pour 0 degré
  digitalWrite(servoPin, LOW);
  delay(100);

  // Configuration des broches des moteurs en sortie
  pinMode(MoteurD_IN1, OUTPUT);
  pinMode(MoteurD_IN2, OUTPUT);
  pinMode(MoteurD_IN3, OUTPUT);
  pinMode(MoteurD_IN4, OUTPUT);

  pinMode(MoteurG_IN1, OUTPUT);
  pinMode(MoteurG_IN2, OUTPUT);
  pinMode(MoteurG_IN3, OUTPUT);
  pinMode(MoteurG_IN4, OUTPUT);

  // Configuration des broches des buzzer en entrée et sortie
  pinMode(buzzer1_led,OUTPUT);
  pinMode(buzzer1_bouton,INPUT_PULLUP);
  pinMode(buzzer2_led,OUTPUT);
  pinMode(buzzer2_bouton,INPUT_PULLUP);

  //Estompage des LED des boutons d'arcade 
  digitalWrite(buzzer1_led,LOW);
  digitalWrite(buzzer2_led,LOW);

  delay(2000); //Attente pour laisser le temps à l'HC05 de se connecter

  //Initialisation de la carte SD et gestion de l'erreur
  HC05.println("Initialisation de la carte SD...");
  if (!SD.begin(53)) {
    HC05.println("Erreur d'initialisation!");
    while (1);  //attendre
  }
  HC05.println("Initialisation terminée.");
  delay(200);

  //Si aucun n'appareil n'envoie quoi que ce soit à l'HC05, on attend :
  while(!HC05.available()); 

  //Sinon, on reçoit le nom de l'image, qui se termine par un "*" :
  if (HC05.available()) { String NomImage = HC05.readStringUntil('*')+ ".bmp";
  delay(100);
  HC05.print(NomImage);
  BMPenJeu(NomImage); }
  
}
void loop() {
}
void BMPenJeu(String NomImage) {
  /*On possède un fichier NomImage, de la forme "figure.bmp", reçu par l'HC05 auparavant. 
  Cette fonction, qui est la principale, lit ligne par ligne les données de cette image, après avoir 
  vérifié son existence, en assignant 1 à un pixel considéré noir, et donc à tracer, 0 sinon. 
  Elle trace ensuite l'image au tableau.*/

  if (!SD.exists(NomImage)) {
    //Si le fichier n'existe pas sur la carte, le fichier devient celui par 
    //défault qui est le logo de l'université/ENSIM
    NomImage="univ.bmp";}
  File bmpImage = SD.open(NomImage, FILE_READ); //Ouverture du fichier

  //On recupère des infos qu'une image BMP possède dans un entête, à savoir :
  // - le décalage à partir duquel les données des pixels de l'image BMP commencent dans le fichier
  int dataStartingOffset = LireLesValeursDesNOctets(&bmpImage, 0x0A, 4);
  // - la largeur de l'image
  uint8_t largeur = LireLesValeursDesNOctets(&bmpImage, 0x12, 4);
  // - la hauteur de l'image
  uint8_t hauteur = LireLesValeursDesNOctets(&bmpImage, 0x16, 4);
  
  //Affichage des valeurs pour l'animateur
  HC05.println(largeur);
  HC05.println(hauteur);
  delay(200);

  //On crée deux tableaux booléens qui stockeront s'il faut tracer un point (1) ou non (0)
  bool PixelNoir1[largeur];  // Tableau bouléen pour stocker les valeurs des pixels de la ligne précédente
  bool PixelNoir2[largeur];  // Tableau bouléen pour stocker les valeurs des pixels de la ligne mise à jour

    // Initialiser les tableaux à 0
  for (int i = 0; i < largeur; i++) {
    PixelNoir1[i] = 0;
    PixelNoir2[i] = 0;
  }


  //On lit la taille des pixels
  int taillePixels = LireLesValeursDesNOctets(&bmpImage, 0x1C, 2);

  if (taillePixels != 24) {
    //Ce programme n'utilise que des images 24 bpp, c'est-à-dire
    //"24 bits per pixel", soit chaque pixel représente 3 octets : R, G et B
    HC05.println("L'image n'est pas 24 bpp");
    while (1)
      ;
  }

  bmpImage.seek(dataStartingOffset);  //Passer l'entète

  //Initialisation octets R,G et B
  byte R, G, B;
  int y = 0;
  int x = 0;
  int nbPasY=0;
  

  for (int i = 0; i < hauteur; i++) {//POUR CHAQUE LIGNE DE L'IMAGE

    //Remplacer PixelNoir1 par PixelNoir2
    for (int i = 0; i < largeur; i++) {
      PixelNoir1[i] = PixelNoir2[i];
    }
    //Réinitialiser PixelNoir2
    for (int i = 0; i < largeur; i++) {
      PixelNoir2[i] = 0;
    }

    int index = 0;  //Index du pixel
    for (int j = 0; j < largeur; j++) { //POUR CHAQUE COLONNE OU PIXEL
      //On lit les valeurs RGB
      B = bmpImage.read();
      G = bmpImage.read();
      R = bmpImage.read();

      //On passe le pixel en niveau de gris
      int niveauDeGris = (R + G + B) / 3;
      if (niveauDeGris <= 140) { 
        //Si le niveau de gris est en dessous d'un plafond (140), on le considère comme Noir
        PixelNoir2[index] = 1;
      }
      index++;
    }
    
    //On affiche la ligne de pixels pour l'animateur
    HC05.println("Ligne "+ String(y) + ":");
    for (int i = 0; i < largeur; i++) {  HC05.print(PixelNoir2[i]); }
    
    //Parcour et tracé des Pixels
    int Rang;
    bool Sens = (y % 2==0) ; // Sens de balayage alternatif basé sur la position actuelle y
   
    /* Initialisation de Rang en fonction du sens : 
    - si on trace vers la droite, le rang initial est de 0 et augmentera.
    - si on trace vers la gauche, le rang initial est le largeur-1 
      (dernier rang de PixelNoir2) et diminuera. */

    if (Sens) { Rang =  0 ;} 
    else{ Rang = largeur - 1;} 
    while (Rang >= 0 && Rang < largeur) { // Vérification des limites de Rang
    
      //l'un des 2 joueurs (ou une des deux équipes) tente une réponse si l'état de son buzzer change.
      //On a alors l'existence (Reponse=1), ou non (Reponse=0) d'une réponse
      bool Reponse1=Buzzer1();
      bool Reponse2=Buzzer2();
      bool Reponse = (Reponse1 || Reponse2); 

      stopActionne=0;

      String Commande=""; //Initialisation de la chaine de commande
      if (HC05.available()) { Commande = HC05.readStringUntil('+');
      HC05.println(Commande); //Attestation de la commande envoyée
      if (Commande=="stop"){
        //Si la commande stop est envoyée, le jeu s'arrête
        stopActionne = 1;
      }
      if (Commande=="etalonnage"){
        //Si la commande etalonnage est envoyée, le jeu s'arrête et l'étalonnage est enclenché
        etalonnageActionne = 1;
        stopActionne = 1;
      }}
      if (Reponse){stopActionne=1;}  //En attente de traitement de la réponse, le jeu s'arrète
      while (stopActionne){
        //Pendant l'arrêt, on vérifie les commandes envoyées par l'HC05
        if (HC05.available()) { Commande = HC05.readStringUntil('+'); }
          if (Commande=="vrai"){
            //Si la commande est "vrai", alors la led du buzzer qui a donné la bonne réponse clignote 20 fois

            HC05.println("vrai");
            HC05.println(F("Terminé !!")); 
          
            //La led du buzzer qui a donné la bonne réponse clignote 20 fois
            if (Reponse1){
              for (int i=0; i<20;i++){
                digitalWrite(buzzer1_led,HIGH); delay(1000);
                digitalWrite(buzzer1_led,LOW); delay(1000);
                }
            }
            else if (Reponse2){
              for (int i=0; i<20;i++){
              digitalWrite(buzzer2_led,HIGH); delay(1000);
              digitalWrite(buzzer2_led,LOW); delay(1000);
              }
            }
      }
      if (Commande=="start" || Commande=="faux"){
          //Si la reponse est fausse ou que le joueur a appuyé par accident,
          //le jeu reprend et les buzzer s'éteignent 
          HC05.print("Cest reparti");
          digitalWrite(buzzer2_led,LOW);
          digitalWrite(buzzer1_led,LOW);
          stopActionne=0;}
    
      if (etalonnageActionne){
        //On retourne à la postion (0,0)
        HC05.println(nbPasX);
        HC05.println(nbPasY);
        if (Sens){ Moteurs('G',nbPasX);x=0;nbPasX=0;}
        else {Moteurs('G',11500-nbPasX);x=0;nbPasX=0;}
        Moteurs('H',nbPasY*3);y=0;nbPasY=0;
        etalonnageActionne=0;}
      
        
        
      }
      
      delay(10);
      
      
       if (PixelNoir2[Rang] == 1) {
        //Vérifier si le pixel est Noir au rang Rang
        //On baisse le crayon
        digitalWrite(servoPin, HIGH);
        delayMicroseconds(1000); // Durée de l'impulsion pour 90 degré
        digitalWrite(servoPin, LOW);
        delay(10); // Attente

        if (Rang < largeur - 2 && PixelNoir2[Rang + 1] == 1) {
          
          if (Sens){Moteurs('D',122);x++;}
          
          else{Moteurs('D',115);
          delay(50);
          x++;nbPasX+=115;
          Moteurs('G',115);
          delay(50);
          x--;nbPasX-=115;
          Moteurs('G',125);
          x--;nbPasX-=125;}
        }
        // Vérifier la case de PixelNoir2 au même indice que PixelNoir1
        else if (PixelNoir1[Rang] == 1) {
          //Si un pixel noir est en haut, on monte et on descend
          Moteurs('H',115);
          delay(50);
          y--;nbPasY-=115;
          Moteurs('B',115);
          delay(50);
          y++;nbPasY+=115;

          //Avancer :
          if (Sens){Moteurs('D',122);x++;nbPasX+=122;}
          else{Moteurs('G',115);
          delay(50);
          x--;nbPasX-=115;}
        } 
        else if (Rang < largeur - 1 && PixelNoir1[Rang + 1] == 1) {
          //Si un pixel noir est à la diagonale supérieure droite

          Moteurs('>',115);
          delay(50);
          x++;nbPasX+=81;
          y--;nbPasY-=81;
          Moteurs('p',115);
          delay(50);
          x--;nbPasX-=81;
          y++;nbPasY+=81;

          //Avancer :
          if (Sens){Moteurs('D',115);
          x++;nbPasX+=115;}
          else{Moteurs('G',115);
          x--;nbPasX+=115;}
        } 
        else if (Rang > 0 && PixelNoir1[Rang - 1] == 1) {
          //Si un pixel noir est à la diagonale supérieure gauche
          Moteurs('<',115);
          delay(50);
          x--;nbPasX-=81;
          y--;nbPasY-=81;
          Moteurs('q',115);
          delay(50);
          x++;nbPasX+=81;
          y++;nbPasY+=81;
          //Avancer :
          if (Sens){Moteurs('D',115);x++;}
          else{Moteurs('G',115);x--;}
          }
        else {
          //On lève le crayon (traçage d'un point)
          digitalWrite(servoPin, HIGH);
          delayMicroseconds(2000); // Durée de l'impulsion pour 0 degré
          digitalWrite(servoPin, LOW); 
          delay(10);}
        }        
       else {
        //On lève le crayon
        digitalWrite(servoPin, HIGH);
        delayMicroseconds(2000); // Durée de l'impulsion pour 0 degré
        digitalWrite(servoPin, LOW);
        delay(100);
        //Avancer :
        if (Sens){Moteurs('D',115);
        x++; nbPasX+=115;}
        else{Moteurs('G',115);
        x--; nbPasX-=115;}
      }
         
      if (Sens){Rang++;}
      else{Rang--;}
      delay(10);
        
    }//fermeture de la lecture des colonnes
    //On passe à la ligne suivante en allant vers le bas
    Moteurs('B',50);
    delay(10);
    y++;nbPasY+=50;
    //On applique une correction vers la droite pour éviter un décalage vers la gauche
    //fréquemment observé
    if (y%2==0){Moteurs('D',115); x++;nbPasX+=115;}
  }

//fermeture du fichier à la fin
bmpImage.close();

HC05.println(F("Ecriture terminée"));
}

// ----- LES FONCTIONS UTILISEES -----

// -- Image
//fonction qui lit les octets en position données dans l'image
int LireLesValeursDesNOctets(File *p_fichier, uint8_t position, byte nOctets) {  
  /*Cette fonction prend en argument le fichier que l'on étudie, la position du pixel (de la forme 0x00)
  et le nombre d'octets à lire. Elle retourne un entier*/

  if (nOctets > 4)
  /* Vérifie si le nombre d'octets à lire est supérieur à 4
   Si c'est le cas, la fonction retourne immédiatement 0.
   Cela assure que la fonction est utilisée correctement pour lire jusqu'à 4 octets à la fois.*/
    return 0;

  //On déplace le curseur de lecture du fichier vers la position voulue
  p_fichier->seek(position);

  // Initialise le poids du bit le plus faible à 1 et le résultat à 0.
  int poids = 1;
  int resultat = 0;

  for (; nOctets; nOctets--) {
    // Pour toute valeur de nOctets non nulle, on lit un octet à partir de l'image 
    // et l'ajoute au résultat, multiplié par son poids actuel.
    resultat += poids * p_fichier->read();
    
    // On décale le poids d'un octet vers la gauche pour traiter le prochain octet.
    poids <<= 8; 
  }
  return resultat; //Retourne le résultat qui est un entier
}

// -- Moteurs
// Fonction pour déplacer le stepper du moteur droit
void StepperDroit(int numPasD){
/*Cette fonction prend en argument le numero du pas que l'on veut effectuer et 
selon sa valeur, envoie une séquence d'ordre aux 4 bobines du moteur droit*/

    switch(numPasD){
    case 0:
    digitalWrite(MoteurD_IN1, LOW);
    digitalWrite(MoteurD_IN2, LOW);
    digitalWrite(MoteurD_IN3, LOW);
    digitalWrite(MoteurD_IN4, HIGH);
    break;

    case 1:
    digitalWrite(MoteurD_IN1, LOW);
    digitalWrite(MoteurD_IN2, LOW);
    digitalWrite(MoteurD_IN3, HIGH);
    digitalWrite(MoteurD_IN4, HIGH);
    break;

    case 2:
    digitalWrite(MoteurD_IN1, LOW);
    digitalWrite(MoteurD_IN2, LOW);
    digitalWrite(MoteurD_IN3, HIGH);
    digitalWrite(MoteurD_IN4, LOW);
    break;

    case 3:
    digitalWrite(MoteurD_IN1, LOW);
    digitalWrite(MoteurD_IN2, HIGH);
    digitalWrite(MoteurD_IN3, HIGH);
    digitalWrite(MoteurD_IN4, LOW);
    break;

    case 4:
    digitalWrite(MoteurD_IN1, LOW);
    digitalWrite(MoteurD_IN2, HIGH);
    digitalWrite(MoteurD_IN3, LOW);
    digitalWrite(MoteurD_IN4, LOW);
    break;

    case 5:
    digitalWrite(MoteurD_IN1, HIGH);
    digitalWrite(MoteurD_IN2, HIGH);
    digitalWrite(MoteurD_IN3, LOW);
    digitalWrite(MoteurD_IN4, LOW);
    break;

    case 6:
    digitalWrite(MoteurD_IN1, HIGH);
    digitalWrite(MoteurD_IN2, LOW);
    digitalWrite(MoteurD_IN3, LOW);
    digitalWrite(MoteurD_IN4, LOW);
    break;

    case 7:
    digitalWrite(MoteurD_IN1, HIGH);
    digitalWrite(MoteurD_IN2, LOW);
    digitalWrite(MoteurD_IN3, LOW);
    digitalWrite(MoteurD_IN4, HIGH);
    break;

    case 8: //Moteur Immobile
    digitalWrite(MoteurD_IN1, LOW);
    digitalWrite(MoteurD_IN2, LOW);
    digitalWrite(MoteurD_IN3, LOW);
    digitalWrite(MoteurD_IN4, LOW);
    break;
  }

}


// Fonction pour déplacer le stepper du moteur gauche
void StepperGauche(int numPasG){
  /*Cette fonction prend en argument le numero du pas que l'on veut effectuer et 
  selon sa valeur, envoie une séquence d'ordre aux 4 bobines du moteur gauche*/
  switch(numPasG){
    case 0:
    digitalWrite(MoteurG_IN1, LOW);
    digitalWrite(MoteurG_IN2, LOW);
    digitalWrite(MoteurG_IN3, LOW);
    digitalWrite(MoteurG_IN4, HIGH);
    break;

    case 1:
    digitalWrite(MoteurG_IN1, LOW);
    digitalWrite(MoteurG_IN2, LOW);
    digitalWrite(MoteurG_IN3, HIGH);
    digitalWrite(MoteurG_IN4, HIGH);
    break;

    case 2:
    digitalWrite(MoteurG_IN1, LOW);
    digitalWrite(MoteurG_IN2, LOW);
    digitalWrite(MoteurG_IN3, HIGH);
    digitalWrite(MoteurG_IN4, LOW);
    break;

    case 3:
    digitalWrite(MoteurG_IN1, LOW);
    digitalWrite(MoteurG_IN2, HIGH);
    digitalWrite(MoteurG_IN3, HIGH);
    digitalWrite(MoteurG_IN4, LOW);
    break;

    case 4:
    digitalWrite(MoteurG_IN1, LOW);
    digitalWrite(MoteurG_IN2, HIGH);
    digitalWrite(MoteurG_IN3, LOW);
    digitalWrite(MoteurG_IN4, LOW);
    break;

    case 5:
    digitalWrite(MoteurG_IN1, HIGH);
    digitalWrite(MoteurG_IN2, HIGH);
    digitalWrite(MoteurG_IN3, LOW);
    digitalWrite(MoteurG_IN4, LOW);
    break;

    case 6:
    digitalWrite(MoteurG_IN1, HIGH);
    digitalWrite(MoteurG_IN2, LOW);
    digitalWrite(MoteurG_IN3, LOW);
    digitalWrite(MoteurG_IN4, LOW);
    break;

    case 7:
    digitalWrite(MoteurG_IN1, HIGH);
    digitalWrite(MoteurG_IN2, LOW);
    digitalWrite(MoteurG_IN3, LOW);
    digitalWrite(MoteurG_IN4, HIGH);
    break;

    case 8: //Moteur Immobile
    digitalWrite(MoteurG_IN1, LOW);
    digitalWrite(MoteurG_IN2, LOW);
    digitalWrite(MoteurG_IN3, LOW);
    digitalWrite(MoteurG_IN4, LOW);
    break;
  }
}

// Fonction pour déplacer les moteurs en fonction du mouvement spécifié et du nombre de pas donné
void Moteurs(char Mouvement, int nbPas) {
  /*Fonction qui permet le mouvement du Crayon, c'est à dire le mouvement simultanné des deux moteurs
  dans des directions opposées ou égales selon le mouvement effectué. */

  int numPasGauche=0;
  int numPasDroite=0;
  bool DiagG=0;
  bool DiagD=0;
  bool DirectionDroite;
  bool DirectionGauche;

  // Détermination de la direction des moteurs en fonction du mouvement spécifié : 1 = Sens anti-horaire, 0 = Sens horaire
  switch(Mouvement){
    case 'B' : 
    DirectionDroite=1;
    DirectionGauche=1;

    break;
    case 'H' : 
    DirectionDroite=0;
    DirectionGauche=0;
    break;
    case 'G': 
    DirectionDroite=1;
    DirectionGauche=0;
    break;
    case 'D' : 
    DirectionDroite=0;
    DirectionGauche=1;
    break;
    case '<' : 
    DirectionDroite=1;
    DirectionGauche=0;
    DiagG=1;
    break;
    case '>' : 
    DiagD=1;
    DirectionDroite=0;
    DirectionGauche=1;
    break;
    case 'p' : 
    DiagD=1;
    DirectionDroite=1;
    DirectionGauche=1;
     break;
    case 'q' : 
    DiagG=1;
    DirectionDroite=0;
    DirectionGauche=1;
    break;
  }
  for (int x=0;x<nbPas;x++){
    if (DiagG) {
      //Si on trace une diagonale, on immobilise le moteur opposé au sens de la diagonale. 
      //Pour une diagonale à gauche, on immobilise le droit
      StepperDroit(8);
    } else {
      StepperDroit(numPasDroite);
    }
    if (DiagD) {
      //Pour une diagonale à droite, on immobilise le gauche
      StepperGauche(8);}
    else {
      StepperGauche(numPasGauche);
    }
    delayMicroseconds(1000);
    // Incrémente ou décrémente le nombre de pas en fonction de la direction
    if (DirectionDroite==0){ numPasDroite++ ;}
    else{numPasDroite-- ;}
    if (DirectionGauche==1){ numPasGauche++ ;}
    else{numPasGauche-- ;}
    
    // Si l'un des nombre de pas dépasse 7, on le réinitialise à 0, s'il est inférierieur à 0 on le réinitialise à 7
    if (numPasDroite>7){numPasDroite=0;}
    if (numPasDroite<0){numPasDroite=7;}
    if (numPasGauche>7){numPasGauche=0;}
    if (numPasGauche<0){numPasGauche=7;}
  } 
}

// -- Boutons d'arcade
//Fonction qui vérifie le changement d'état du bouton d'arcade 1 (Rouge)
bool Buzzer1(){
  //Fonction qui retoune un booléen Reponse, qui indique une variation (1) ou non (0) de l'etat du buzzer 1

  bool Reponse=0;
  //Lecture du buzzer1
  int lectureBuzzer1 = digitalRead(buzzer1_bouton);

  if (lectureBuzzer1 != dernierEtat_bouton1) {
    //Si l'état a changé, on attend pour compenser tout rebondissement mécanique du bouton. 
    //Ensuite, on lit à nouveau l'état du bouton.
    delay(50); 
    lectureBuzzer1 = digitalRead(buzzer1_bouton); 

    if (lectureBuzzer1 != dernierEtat_bouton1) {
      // Si l'état du bouton poussoir a effectivement changé (après vérification du rebond), 
      //on met à jour l'état précédent du bouton. 
      
      dernierEtat_bouton1 = lectureBuzzer1;

      // Si le bouton est enfoncé
      if (lectureBuzzer1 == LOW) {
        Reponse=1; //On a effectivement une tentative de réponse
        digitalWrite(buzzer1_led,HIGH); //La led du bouton s'allume
      } else {

        digitalWrite(buzzer1_led,LOW); //Sinon, la led du bouton est éteinte
      }
    }
  }
  return (Reponse);
 }
//Fonction qui vérifie le changement d'état du bouton d'arcade 2 
bool Buzzer2(){
  //Fonction qui retoune un booléen Reponse, qui indique une variation (1) ou non (0) de l'etat du buzzer 2

  bool Reponse=0;
  //Lecture du buzzer2
  int lectureBuzzer2 = digitalRead(buzzer2_bouton);

  if (lectureBuzzer2 != dernierEtat_bouton2) {
    //Si l'état a changé, on attend pour compenser tout rebondissement mécanique du bouton. 
    //Ensuite, on lit à nouveau l'état du bouton.
    delay(50); 
    lectureBuzzer2 = digitalRead(buzzer2_bouton); 

    if (lectureBuzzer2 != dernierEtat_bouton2) {
      // Si l'état du bouton poussoir a effectivement changé (après vérification du rebond), 
      //on met à jour l'état précédent du bouton. 
      
      
      dernierEtat_bouton2 = lectureBuzzer2;

      // Si le bouton est enfoncé
      if (lectureBuzzer2 == LOW) {
        Reponse=1; //On a effectivement une tentative de réponse
        digitalWrite(buzzer2_led,HIGH); //La led du bouton s'allume
      } else {

        digitalWrite(buzzer2_led,LOW); //Sinon, la led du bouton est éteinte
      }
    }
  }
  return (Reponse);
 }

 //end.