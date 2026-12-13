#ifndef AST_H
#define AST_H

typedef enum {
    NODE_SHEET,
    NODE_TEMPO,
    NODE_KEY,
    NODE_TIME,
    NODE_MEASURE,
    NODE_NOTE,
    NODE_REST
} NodeType;

typedef struct ASTNode {

    NodeType type;

    // Musical attributes
    int duration;
    char pitch;
    char accidental;
    int octave;

    // Sheet attributes
    int tempo;
    int numerator;
    int denominator;

    // Tree connections
    struct ASTNode *child;
    struct ASTNode *sibling;

} ASTNode;

ASTNode *createNode(NodeType type);

void printAST(const ASTNode *node, int depth);

void freeAST(ASTNode *node);

#endif