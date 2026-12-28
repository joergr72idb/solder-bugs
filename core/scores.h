/* The online high score list (core/scores.c, server/scores.py) */
extern const unsigned char online;          /* 1 = built with `make SCORES=address` */
void online_scores(unsigned int score);     /* after a game: asks for 3 letters, sends the score (in tens),
                                               shows the ten best */
