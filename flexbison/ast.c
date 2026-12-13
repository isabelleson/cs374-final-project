#include <stdio.h>
#include <stdlib.h>
#include "ast.h"

ASTNode *createNode(NodeType type) {

    ASTNode *node = malloc(sizeof(ASTNode));

    if (node == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    *node = (ASTNode){ .type = type };

    return node;
}

void printAST(const ASTNode *node, int depth) {

    while (node != NULL) {

        // Indent based on tree depth
        printf("%*s", depth * 2, "");

        switch (node->type) {

            case NODE_SHEET:
                printf("Sheet");
                break;

            case NODE_TEMPO:
                printf("Tempo %d", node->tempo);
                break;

            case NODE_KEY:
                printf("Key %c", node->pitch);

                if (node->accidental != '\0') {
                    putchar(node->accidental);
                }

                break;

            case NODE_TIME:
                printf("Time %d/%d",
                       node->numerator,
                       node->denominator);
                break;

            case NODE_MEASURE:
                printf("Measure");
                break;

            case NODE_NOTE:
                printf("Note %c", node->pitch);

                if (node->accidental != '\0') {
                    putchar(node->accidental);
                }

                printf("%d duration=%d",
                       node->octave,
                       node->duration);
                break;

            case NODE_REST:
                printf("Rest duration=%d", node->duration);
                break;
        }

        printf("\n");

        // Visit children
        printAST(node->child, depth + 1);

        // Move to the next sibling
        node = node->sibling;
    }
}

void freeAST(ASTNode *node) {

    while (node != NULL) {

        ASTNode *next = node->sibling;

        freeAST(node->child);

        free(node);

        node = next;
    }
}