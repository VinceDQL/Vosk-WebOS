#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

int main(int argc, char* argv[]) {
    const char* model_path = "/media/internal/.voxa/model";
    if (argc > 1) model_path = argv[1];

    printf("Vosk Model Probe\n");
    printf("Checking: %s\n", model_path);

    DIR* dir = opendir(model_path);
    if (!dir) {
        perror("Cannot open model directory");
        printf("\nUsage: vosk_probe <model_path>\n");
        printf("Model must contain: am.wav, conf.txt, ivector.proto, ids.txt, final.icf, final.inf, final.tdim, final.uni, fst.txt, list.funcs, machine.cfg, model_type.txt, words.txt\n");
        return 1;
    }

    struct dirent* entry;
    int found = 0;
    const char* required[] = {"am.wav", "conf.txt", "fst.txt", "words.txt", "model_type.txt", nullptr};

    printf("\nRequired files:\n");
    for (int i = 0; required[i]; i++) {
        bool ok = false;
        while ((entry = readdir(dir))) {
            if (strcmp(entry->d_name, required[i]) == 0) {
                ok = true;
                break;
            }
        }
        rewinddir(dir);
        printf("  %s: %s\n", required[i], ok ? "FOUND" : "MISSING");
        if (ok) found++;
    }

    closedir(dir);

    char size_cmd[256];
    snprintf(size_cmd, sizeof(size_cmd), "du -sh %s 2>/dev/null || echo 'unknown'", model_path);
    printf("\nModel size: ");
    system(size_cmd);

    printf("\nVosk model probe complete.\n");
    return (found == 4) ? 0 : 1;
}