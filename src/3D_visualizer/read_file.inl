Config config = {0};

int read_config(const char* filename, Config* config) {
    printf("Opening %s...\n", filename);
    FILE* file = fopen(filename, "r");
    if (file == NULL) {
        fprintf(stderr, "Error: Could not open config file %s\n", filename);
        return FAILURE;
    }

    char line[512];
    while (fgets(line, sizeof(line), file)) {
        char* trimmed = trim(line);
        if (strlen(trimmed) == 0 || trimmed[0] == '/' || trimmed[0] == '#') {
            continue;
        }
        char* key;
        char* value;
        parse_line(trimmed, &key, &value);
        if (!key || !value) continue;

        if (strcmp(key, "tracks_to_plot") == 0) {
            strncpy(config->tracks_to_plot, value, sizeof(config->tracks_to_plot) - 1);
            config->tracks_to_plot[sizeof(config->tracks_to_plot) - 1] = '\0';
        } else if (strcmp(key, "horizontal_radius") == 0) {
            config->horizontal_radius = atof(value);
        } else if (strcmp(key, "vertical_radius") == 0) {
            config->vertical_radius = atof(value);
        } else if (strcmp(key, "debug_prints") == 0) {
            config->debug = atoi(value);
        }
    }
    fclose(file);
    return SUCCESS;
}

void read_track_list(const char* filename) {
    printf("Opening %s...\n", filename);
    FILE* file = fopen(filename, "r");
    if (!file) {
        printf("Failed to open %s\n", filename);
        exit(1);
    }

    const char* fname = "color.cmap";
    FILE* colorf = fopen(fname, "r");
    if(compile_color_config(colorf) == SUCCESS) {
      printf("Compiled %s successfully!\n",fname);
    } else {
      fprintf(stderr,"Failed to compile %s!\n",fname);
      //NOTE should we exit here?
      exit(1);
    }

    char line[256];
    fgets(line, sizeof(line), file); // Skip header

    int count = 0;
    //TODO Replace with fseek end, see NOTE
    while (fgets(line, sizeof(line), file)) count++;
    numTracks = count;
    tracks = (Track*)calloc(numTracks, sizeof(Track));
    rewind(file); //NOTE seek END and then rewind should be better
    fgets(line, sizeof(line), file); // Skip header again

    int i = 0;
    while (fgets(line, sizeof(line), file) && i < numTracks) {
        sscanf(line, "%u,%f,%f,%f, %f,%f,%f, %f,%f, %u, %u,%f, %f",
               &tracks[i].id,
               &tracks[i].start_x, &tracks[i].start_y, &tracks[i].start_z,
               &tracks[i].end_x, &tracks[i].end_y, &tracks[i].end_z,
               &tracks[i].b, &tracks[i].c,
               &tracks[i].g_code,
               &tracks[i].laser_status,  &tracks[i].laser_power,
               &tracks[i].machine_speed);
        tracks[i].hradius = config.horizontal_radius;
        tracks[i].vradius = config.vertical_radius;
        tracks[i].color = (Color){0,0,0};
        map_color(&tracks[i]); //NOTE Uses compiled color_mapper AST
        i++;
    }
    fclose(file);
    if (colorf) fclose(colorf);
}
