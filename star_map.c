#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#define WIDTH 80
#define HEIGHT 24
#define PI 3.1415926535

// --- DATA STRUCTURES ---

typedef struct {
    char name[30];
    double lat;
    double lon;
} Continent;

typedef struct {
    char name[30];
    double ra;
    double dec;
    double mag;
} Star;

typedef struct {
    int x;
    int y;
    int visible;
} Point;

Star stars[500];
int star_count = 0;

Continent continents[] = {
    {"Africa", 0.0, 20.0},
    {"Antarctica", -90.0, 0.0},
    {"Asia", 45.0, 100.0},
    {"Europe", 50.0, 10.0},
    {"North America", 40.0, -100.0},
    {"Oceania", -25.0, 135.0},
    {"South America", -15.0, -60.0}
};
int cont_count = 7;

// --- INPUT HELPERS  ---

// Safe string cleaner (removes newline)
void clean_string(char *str) {
    char *p = strchr(str, '\n');
    if (p) *p = 0;
}

// Case-insensitive compare
int str_equals_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower(*a) != tolower(*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}

// 1. CONTINENT INPUT
int get_valid_continent() {
    char buffer[100];
    while (1) {
        printf("> ");
        if (!fgets(buffer, sizeof(buffer), stdin)) exit(0);
        clean_string(buffer);

        // Check if user typed a Number (1-7)
        if (isdigit(buffer[0])) {
            int val = atoi(buffer);
            if (val >= 1 && val <= cont_count) {
                return val - 1; // Return index (0-6)
            }
        }
        // Check if user typed a Name ("Africa", "asia", etc.)
        else {
            for (int i = 0; i < cont_count; i++) {
                if (str_equals_ci(buffer, continents[i].name)) {
                    return i;
                }
            }
        }
        printf("Invalid input. Please enter 1-7 or the continent name (e.g., 'Asia').\n");
    }
}

// 2. MONTH INPUT
int get_valid_month() {
    char buffer[100];
    const char *months[] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };

    while (1) {
        printf("Month (1-12 or Name): ");
        if (!fgets(buffer, sizeof(buffer), stdin)) exit(0);
        clean_string(buffer);

        // Check Number
        if (isdigit(buffer[0])) {
            int val = atoi(buffer);
            if (val >= 1 && val <= 12) return val;
        } 
        // Check Name
        else {
            for (int i = 0; i < 12; i++) {
                // Check full name OR 3-letter abbreviation (Jan, Feb)
                if (str_equals_ci(buffer, months[i]) || 
                   (strlen(buffer) == 3 && strncasecmp(buffer, months[i], 3) == 0)) {
                    return i + 1;
                }
            }
        }
        printf("Invalid month. Please enter 1-12 or a valid month name.\n");
    }
}

// 3. YEAR INPUT
int get_valid_year() {
    char buffer[100];
    while (1) {
        printf("Year (0 to 2000): ");
        if (!fgets(buffer, sizeof(buffer), stdin)) exit(0);
        clean_string(buffer);

        // Allow negative years (BC)
        if (isdigit(buffer[0]) || (buffer[0] == '-' && isdigit(buffer[1]))) {
            int val = atoi(buffer);
            // Let's set a sane limit so the math doesn't explode
            if (val >= -5000 && val <= 5000) return val;
        }
        printf("Invalid year. Please enter a numeric year.\n");
    }
}

// --- MATH & DRAWING ---

double to_rad(double deg) { return deg * (PI / 180.0); }

void load_stars() {
    FILE *f = fopen("stars.txt", "r");
    if(!f) { printf("Error: stars.txt missing.\n"); exit(1); }
    char line[100];
    while(fgets(line, sizeof(line), f) && star_count < 500) {
        sscanf(line, "%s %lf %lf %lf", 
           stars[star_count].name, &stars[star_count].ra, &stars[star_count].dec, &stars[star_count].mag);
        star_count++;
    }
    fclose(f);
}

//Local Sidereal Time
double calculate_lst(int year, int month, double lon) {
    int day = 15; 
    double hour = 22.0;
    if (month <= 2) { year -= 1; month += 12; }
    double century = floor(year / 100.0);
    double gregorian_factor = 2 - century + floor(century / 4.0);
    double julian_date = floor(365.25 * (year + 4716)) + floor(30.6001 * (month + 1)) + day + gregorian_factor - 1524.5 + (hour / 24.0);
    double d = julian_date - 2451545.0;
    double gmst = 18.697374558 + 24.06570982441908 * d;
    double lst = fmod(gmst + (lon / 15.0), 24.0);
    if (lst < 0) lst += 24.0;
    return lst;
}

Point project_star(Star s, double lst, double lat) {
    Point p;
    // Right Ascenscion
    double ra_rad = to_rad(s.ra * 15.0);
    // Declination
    double dec_rad = to_rad(s.dec);
    double lat_rad = to_rad(lat);
    double lst_rad = to_rad(lst * 15.0);
    //Hour Angle
    double hour_angle = lst_rad - ra_rad;

    double sin_alt = sin(dec_rad) * sin(lat_rad) + cos(dec_rad) * cos(lat_rad) * cos(hour_angle);
    //Altitude
    double alt = asin(sin_alt);

    if (alt < 0) { p.visible = 0; return p; }
    p.visible = 1;

    //Azimuth
    double cos_az = (sin(dec_rad) - sin(alt) * sin(lat_rad)) / (cos(alt) * cos(lat_rad));
    if (cos_az > 1) cos_az = 1;
    if (cos_az < -1) cos_az = -1;
    double az = acos(cos_az);
    if (sin(hour_angle) > 0) az = 2 * PI - az;

    double radius = (PI / 2.0) - alt;
    double screen_scale = HEIGHT / 2.2;
    p.x = (int)(WIDTH / 2 + radius * sin(az) * screen_scale * 2.0);
    p.y = (int)(HEIGHT / 2 - radius * cos(az) * screen_scale);
    return p;
}

void draw_map(int cont_index, int year, int month) {
    double lat = continents[cont_index].lat;
    double lon = continents[cont_index].lon;
    double lst = calculate_lst(year, month, lon);
    
    char screen[HEIGHT][WIDTH];
    for(int y=0; y<HEIGHT; y++) for(int x=0; x<WIDTH; x++) screen[y][x] = ' ';
    screen[HEIGHT/2][WIDTH/2] = '+';

    int visible_stars = 0;
    for(int i=0; i<star_count; i++) {
        Point p = project_star(stars[i], lst, lat);
        if(p.visible && p.x >= 0 && p.x < WIDTH && p.y >= 0 && p.y < HEIGHT) {
            char sym = '.';
            if (stars[i].mag < 0.0) sym = '@';
            else if (stars[i].mag < 1.0) sym = 'O';
            else if (stars[i].mag < 2.0) sym = '*';
            else if (stars[i].mag < 3.0) sym = '+';
            screen[p.y][p.x] = sym;
            visible_stars++;
        }
    }

    printf("\n=== SKY OVER %s ===\n", continents[cont_index].name);
    printf("Date: %d-%02d | Lat: %.2f | Stars: %d\n", year, month, lat, visible_stars);
    printf("--------------------------------------------------------------------------------\n");
    for(int y=0; y<HEIGHT; y++) {
        for(int x=0; x<WIDTH; x++) putchar(screen[y][x]);
        putchar('\n');
    }
}

// --- MAIN ---

int main() {
    load_stars();
    
    printf("\n--- CONTINENT SELECTION ---\n");
    for(int i=0; i<cont_count; i++) {
        printf("%d. %s\n", i+1, continents[i].name);
    }
    printf("Select by Number (1-7) or Name:\n");
    
    // Use the robust input functions
    int choice_idx = get_valid_continent();
    int year = get_valid_year();
    int month = get_valid_month();

    draw_map(choice_idx, year, month);

    return 0;
}