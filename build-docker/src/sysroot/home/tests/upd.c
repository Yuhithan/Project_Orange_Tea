#include <stdio.h>

int main() {
    FILE *source, *destination;
    int ch;

    source = fopen("home/version.txt", "r");
    destination = fopen("home/actual_Version.txt", "w");

    if (source == NULL) {
        printf("Unable to open source file.\n");
        return 1;
    }

    if (destination == NULL) {
        printf("Unable to open destination file.\n");
        fclose(source);
        return 1;
    }
    while ((ch = fgetc(source)) != EOF) {
        if (fputc(ch, destination) == EOF) {
            printf("Error while writing to destination file.\n");
            fclose(source);
            fclose(destination);
            return 1;
        }
    }
}