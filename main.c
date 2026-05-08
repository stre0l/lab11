#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <windows.h>


#define SIGNATURE "PS"
#define EXT_PRD ".prd"
#define EXT_PRS ".prs"
#define MAX_CMD_LEN 256
#define MAX_NAME_LEN 255
#define HEADER_PRD_SIZE 28   
#define HEADER_PRS_SIZE 8
#define ENTRY_PRS_SIZE 11   

#define ACTIVE 0
#define DELETED -1


typedef enum {
    TYPE_DETAIL = 0,
    TYPE_NODE = 1,
    TYPE_PRODUCT = 2
} ComponentType;


typedef struct {
    uint16_t data_len;
    int32_t first;
    int32_t free;
    char prs_name[16];
} PRDHeader;


typedef struct {
    int32_t first;
    int32_t free;
} PRSHeader;


static FILE* prd_file = NULL;
static FILE* prs_file = NULL;
static PRDHeader prd_header;
static PRSHeader prs_header;
static int is_open = 0;


void clear_input_buffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

const char* type_to_string(ComponentType type) {
    switch (type) {
    case TYPE_DETAIL: return "Деталь";
    case TYPE_NODE: return "Узел";
    case TYPE_PRODUCT: return "Изделие";
    default: return "Неизвестно";
    }
}

int string_to_type(const char* str, ComponentType* type) {
    if (strcmp(str, "Деталь") == 0 || strcmp(str, "деталь") == 0) {
        *type = TYPE_DETAIL;
        return 1;
    }
    else if (strcmp(str, "Узел") == 0 || strcmp(str, "узел") == 0) {
        *type = TYPE_NODE;
        return 1;
    }
    else if (strcmp(str, "Изделие") == 0 || strcmp(str, "изделие") == 0) {
        *type = TYPE_PRODUCT;
        return 1;
    }
    return 0;
}

int check_signature(FILE* f) {
    char sig[2];
    fseek(f, 0, SEEK_SET);
    if (fread(sig, 1, 2, f) != 2) return 0;
    return (sig[0] == 'P' && sig[1] == 'S');
}

int read_prd_header(FILE* f, PRDHeader* hdr) {
    fseek(f, 2, SEEK_SET);
    if (fread(&hdr->data_len, 2, 1, f) != 1) return 0;
    if (fread(&hdr->first, 4, 1, f) != 1) return 0;
    if (fread(&hdr->free, 4, 1, f) != 1) return 0;
    if (fread(hdr->prs_name, 16, 1, f) != 1) return 0;
    return 1;
}

void write_prd_header(FILE* f, PRDHeader* hdr) {
    fseek(f, 0, SEEK_SET);
    fwrite("PS", 1, 2, f);
    fwrite(&hdr->data_len, 2, 1, f);
    fwrite(&hdr->first, 4, 1, f);
    fwrite(&hdr->free, 4, 1, f);
    fwrite(hdr->prs_name, 16, 1, f);
}

int read_prs_header(FILE* f, PRSHeader* hdr) {
    fseek(f, 0, SEEK_SET);
    if (fread(&hdr->first, 4, 1, f) != 1) return 0;
    if (fread(&hdr->free, 4, 1, f) != 1) return 0;
    return 1;
}

void write_prs_header(FILE* f, PRSHeader* hdr) {
    fseek(f, 0, SEEK_SET);
    fwrite(&hdr->first, 4, 1, f);
    fwrite(&hdr->free, 4, 1, f);
}


int read_prd_entry(FILE* f, int32_t offset, int8_t* deleted, int32_t* spec_first, int32_t* next, ComponentType* type, char* name) {
    if (fseek(f, offset, SEEK_SET) != 0) return 0;
    if (fread(deleted, 1, 1, f) != 1) return 0;
    if (fread(spec_first, 4, 1, f) != 1) return 0;
    if (fread(next, 4, 1, f) != 1) return 0;
    uint8_t t;
    if (fread(&t, 1, 1, f) != 1) return 0;
    *type = (ComponentType)t;
    if (fread(name, 1, prd_header.data_len, f) != (size_t)prd_header.data_len) return 0;
    name[prd_header.data_len] = '\0';
    for (int i = prd_header.data_len - 1; i >= 0 && name[i] == ' '; i--) name[i] = '\0';
    return 1;
}

void write_prd_entry(FILE* f, int32_t offset, int8_t deleted, int32_t spec_first, int32_t next, ComponentType type, const char* name) {
    fseek(f, offset, SEEK_SET);
    fwrite(&deleted, 1, 1, f);
    fwrite(&spec_first, 4, 1, f);
    fwrite(&next, 4, 1, f);
    uint8_t t = (uint8_t)type;
    fwrite(&t, 1, 1, f);
    char buf[MAX_NAME_LEN + 1];
    int len = (int)strlen(name);
    if (len > prd_header.data_len) len = prd_header.data_len;
    memcpy(buf, name, len);
    for (int i = len; i < prd_header.data_len; i++) buf[i] = ' ';
    fwrite(buf, 1, prd_header.data_len, f);
}

int read_prs_entry(FILE* f, int32_t offset, int8_t* deleted, int32_t* comp_offset, uint16_t* count, int32_t* next) {
    if (fseek(f, offset, SEEK_SET) != 0) return 0;
    if (fread(deleted, 1, 1, f) != 1) return 0;
    if (fread(comp_offset, 4, 1, f) != 1) return 0;
    if (fread(count, 2, 1, f) != 1) return 0;
    if (fread(next, 4, 1, f) != 1) return 0;
    return 1;
}

void write_prs_entry(FILE* f, int32_t offset, int8_t deleted, int32_t comp_offset, uint16_t count, int32_t next) {
    fseek(f, offset, SEEK_SET);
    fwrite(&deleted, 1, 1, f);
    fwrite(&comp_offset, 4, 1, f);
    fwrite(&count, 2, 1, f);
    fwrite(&next, 4, 1, f);
}

int32_t find_component(const char* name, int active_only) {
    if (!is_open) return -1;
    int entry_size = 1 + 4 + 4 + 1 + prd_header.data_len;
    int32_t pos = HEADER_PRD_SIZE;
    fseek(prd_file, 0, SEEK_END);
    long file_end = ftell(prd_file);
    while (pos + entry_size <= file_end) {
        int8_t deleted;
        int32_t spec_first, next;
        ComponentType type;
        char entry_name[MAX_NAME_LEN + 1];
        if (read_prd_entry(prd_file, pos, &deleted, &spec_first, &next, &type, entry_name)) {
            if ((!active_only || deleted == ACTIVE) && strcmp(entry_name, name) == 0) {
                return pos;
            }
        }
        pos += entry_size;
        fseek(prd_file, pos, SEEK_SET);
    }
    return -1;
}

int has_references(int32_t comp_offset) {
    int32_t curr = prs_header.first;
    while (curr != -1) {
        int8_t deleted;
        int32_t comp_ref;
        uint16_t count;
        int32_t next;
        if (!read_prs_entry(prs_file, curr, &deleted, &comp_ref, &count, &next)) break;
        if (deleted == ACTIVE && comp_ref == comp_offset)
            return 1;
        curr = next;
    }
    return 0;
}

void add_spec_entry(int32_t parent_offset, int32_t child_offset, uint16_t count) {
    int32_t new_offset = prs_header.free;
    if (new_offset == -1) {
        fseek(prs_file, 0, SEEK_END);
        new_offset = ftell(prs_file);
    }
    write_prs_entry(prs_file, new_offset, ACTIVE, child_offset, count, -1);
    if (prs_header.free == new_offset) {
        prs_header.free = new_offset + ENTRY_PRS_SIZE;
        write_prs_header(prs_file, &prs_header);
    }
    int8_t p_del;
    int32_t p_spec, p_next;
    ComponentType p_type;
    char p_name[MAX_NAME_LEN + 1];
    read_prd_entry(prd_file, parent_offset, &p_del, &p_spec, &p_next, &p_type, p_name);
    if (p_spec == -1) {
        p_spec = new_offset;
        write_prd_entry(prd_file, parent_offset, p_del, p_spec, p_next, p_type, p_name);
    }
    else {
        int32_t last = p_spec;
        while (1) {
            int8_t d;
            int32_t comp, nxt;
            uint16_t cnt;
            read_prs_entry(prs_file, last, &d, &comp, &cnt, &nxt);
            if (nxt == -1) break;
            last = nxt;
        }
        int8_t last_del;
        int32_t last_comp, last_next;
        uint16_t last_cnt;
        read_prs_entry(prs_file, last, &last_del, &last_comp, &last_cnt, &last_next);
        last_next = new_offset;
        write_prs_entry(prs_file, last, last_del, last_comp, last_cnt, last_next);
    }
}

// ---------- Глобальная перестройка списка компонентов (сканированием всего файла) ----------
void rebuild_component_list() {
    typedef struct {
        int32_t offset;
        char name[MAX_NAME_LEN + 1];
        ComponentType type;
        int32_t spec_first;
    } CompInfo;

    CompInfo* list = NULL;
    int count = 0;
    int entry_size = 1 + 4 + 4 + 1 + prd_header.data_len;
    int32_t pos = HEADER_PRD_SIZE;
    fseek(prd_file, 0, SEEK_END);
    long file_end = ftell(prd_file);

    while (pos + entry_size <= file_end) {
        int8_t deleted;
        int32_t spec_first, next;
        ComponentType type;
        char name[MAX_NAME_LEN + 1];
        if (read_prd_entry(prd_file, pos, &deleted, &spec_first, &next, &type, name)) {
            if (deleted == ACTIVE) {
                CompInfo* new_list = (CompInfo*)realloc(list, (count + 1) * sizeof(CompInfo));
                if (new_list == NULL) {
                    free(list);
                    fprintf(stderr, "Ошибка памяти\n");
                    return;
                }
                list = new_list;
                list[count].offset = pos;
                strcpy(list[count].name, name);
                list[count].type = type;
                list[count].spec_first = spec_first;
                count++;
            }
        }
        pos += entry_size;
        fseek(prd_file, pos, SEEK_SET);
    }


    for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count; j++) {
            if (strcmp(list[i].name, list[j].name) > 0) {
                CompInfo tmp = list[i];
                list[i] = list[j];
                list[j] = tmp;
            }
        }
    }


    for (int i = 0; i < count; i++) {
        int32_t next = (i + 1 < count) ? list[i + 1].offset : -1;
        write_prd_entry(prd_file, list[i].offset, ACTIVE, list[i].spec_first, next, list[i].type, list[i].name);
    }

    prd_header.first = (count > 0) ? list[0].offset : -1;
    write_prd_header(prd_file, &prd_header);

    free(list);
}


void restore_component_by_name(const char* name) {
    int32_t off = find_component(name, 0);
    if (off == -1) {
        printf("Ошибка: компонент '%s' не найден.\n", name);
        return;
    }
    int8_t deleted;
    int32_t spec_first, next;
    ComponentType type;
    char entry_name[MAX_NAME_LEN + 1];
    read_prd_entry(prd_file, off, &deleted, &spec_first, &next, &type, entry_name);
    if (deleted == ACTIVE) {
        printf("Компонент уже активен.\n");
        return;
    }
    write_prd_entry(prd_file, off, ACTIVE, spec_first, next, type, entry_name);
    int32_t spec_curr = spec_first;
    while (spec_curr != -1) {
        int8_t d;
        int32_t comp, nxt;
        uint16_t cnt;
        read_prs_entry(prs_file, spec_curr, &d, &comp, &cnt, &nxt);
        if (d == DELETED) {
            write_prs_entry(prs_file, spec_curr, ACTIVE, comp, cnt, nxt);
        }
        spec_curr = nxt;
    }
    rebuild_component_list();
    printf("Компонент '%s' восстановлен.\n", name);
}

void restore_all() {
    int entry_size = 1 + 4 + 4 + 1 + prd_header.data_len;
    int32_t pos = HEADER_PRD_SIZE;
    fseek(prd_file, 0, SEEK_END);
    long file_end = ftell(prd_file);
    while (pos + entry_size <= file_end) {
        int8_t deleted;
        int32_t spec_first, next;
        ComponentType type;
        char name[MAX_NAME_LEN + 1];
        if (read_prd_entry(prd_file, pos, &deleted, &spec_first, &next, &type, name)) {
            if (deleted == DELETED) {
                write_prd_entry(prd_file, pos, ACTIVE, spec_first, next, type, name);
            }
        }
        pos += entry_size;
        fseek(prd_file, pos, SEEK_SET);
    }

    int32_t spec_curr = prs_header.first;
    while (spec_curr != -1) {
        int8_t d;
        int32_t comp, nxt;
        uint16_t cnt;
        read_prs_entry(prs_file, spec_curr, &d, &comp, &cnt, &nxt);
        if (d == DELETED) {
            write_prs_entry(prs_file, spec_curr, ACTIVE, comp, cnt, nxt);
        }
        spec_curr = nxt;
    }
    rebuild_component_list();
    printf("Все записи восстановлены.\n");
}


void truncate_files() {
    printf("Truncate: физическое удаление помеченных записей.\n");
    printf("В данной версии не реализовано.\n");
}

void print_spec(int32_t spec_start, int level) {
    int32_t curr = spec_start;
    while (curr != -1) {
        int8_t deleted;
        int32_t comp_offset, next;
        uint16_t count;
        if (!read_prs_entry(prs_file, curr, &deleted, &comp_offset, &count, &next)) break;
        if (deleted == ACTIVE) {
            int8_t c_del;
            int32_t c_spec, c_next;
            ComponentType c_type;
            char c_name[MAX_NAME_LEN + 1];
            if (read_prd_entry(prd_file, comp_offset, &c_del, &c_spec, &c_next, &c_type, c_name)) {
                for (int i = 0; i < level; i++) printf("| ");
                printf("%s x%d\n", c_name, count);
                if (c_type != TYPE_DETAIL) {
                    print_spec(c_spec, level + 1);
                }
            }
        }
        curr = next;
    }
}

void print_component(const char* name) {
    int32_t off = find_component(name, 1);
    if (off == -1) {
        printf("Ошибка: компонент '%s' не найден или удалён.\n", name);
        return;
    }
    int8_t deleted;
    int32_t spec_first, next;
    ComponentType type;
    char entry_name[MAX_NAME_LEN + 1];
    read_prd_entry(prd_file, off, &deleted, &spec_first, &next, &type, entry_name);
    if (type == TYPE_DETAIL) {
        printf("Ошибка: деталь не имеет спецификации.\n");
        return;
    }
    printf("%s\n", entry_name);
    print_spec(spec_first, 1);
}

void print_all_components() {
    printf("Наименование\tТип\n");
    int32_t curr = prd_header.first;
    while (curr != -1) {
        int8_t deleted;
        int32_t spec_first, next;
        ComponentType type;
        char name[MAX_NAME_LEN + 1];
        if (read_prd_entry(prd_file, curr, &deleted, &spec_first, &next, &type, name)) {
            if (deleted == ACTIVE) {
                printf("%s\t%s\n", name, type_to_string(type));
            }
        }
        curr = next;
    }
}


void cmd_create(char* args) {
    char filename[256];
    int max_len;
    char specname[256] = "";
    int n = sscanf(args, "%255s %d %255s", filename, &max_len, specname);
    if (n < 2) {
        printf("Использование: Create имя_файла макс_длина [имя_файла_спецификаций]\n");
        return;
    }
    if (max_len <= 0 || max_len > MAX_NAME_LEN) {
        printf("Ошибка: макс. длина имени от 1 до %d.\n", MAX_NAME_LEN);
        return;
    }
    char prd_path[512];
    strcpy(prd_path, filename);
    if (strstr(prd_path, EXT_PRD) == NULL) strcat(prd_path, EXT_PRD);

    FILE* test = fopen(prd_path, "rb");
    if (test != NULL) {
        int valid_sig = check_signature(test);
        fclose(test);
        if (valid_sig) {
            printf("Файл существует. Перезаписать? (y/n): ");
            int ch = getchar();
            while (getchar() != '\n');
            if (ch != 'y' && ch != 'Y') {
                printf("Операция отменена.\n");
                return;
            }
        }
    }

    char prs_path[512];
    if (n >= 3) {
        strcpy(prs_path, specname);
        if (strstr(prs_path, EXT_PRS) == NULL) strcat(prs_path, EXT_PRS);
    }
    else {
        char base[512];
        strcpy(base, filename);
        char* dot = strrchr(base, '.');
        if (dot) *dot = '\0';
        sprintf(prs_path, "%s%s", base, EXT_PRS);
    }

    prd_file = fopen(prd_path, "wb+");
    if (!prd_file) {
        printf("Ошибка создания %s\n", prd_path);
        return;
    }
    prd_header.data_len = (uint16_t)max_len;
    prd_header.first = -1;
    prd_header.free = HEADER_PRD_SIZE;
    strncpy(prd_header.prs_name, prs_path, 15);
    prd_header.prs_name[15] = '\0';
    write_prd_header(prd_file, &prd_header);

    prs_file = fopen(prs_path, "wb+");
    if (!prs_file) {
        printf("Ошибка создания %s\n", prs_path);
        fclose(prd_file);
        return;
    }
    prs_header.first = -1;
    prs_header.free = HEADER_PRS_SIZE;
    write_prs_header(prs_file, &prs_header);
    is_open = 1;
    printf("Файлы созданы и открыты.\n");
}

void cmd_open(char* args) {
    char filename[256];
    if (sscanf(args, "%255s", filename) != 1) {
        printf("Использование: Open имя_файла\n");
        return;
    }
    char prd_path[512];
    strcpy(prd_path, filename);
    if (strstr(prd_path, EXT_PRD) == NULL) strcat(prd_path, EXT_PRD);
    FILE* f = fopen(prd_path, "rb+");
    if (!f) {
        printf("Файл не найден.\n");
        return;
    }
    if (!check_signature(f)) {
        printf("Неверная сигнатура.\n");
        fclose(f);
        return;
    }
    PRDHeader hdr;
    if (!read_prd_header(f, &hdr)) {
        printf("Ошибка чтения заголовка.\n");
        fclose(f);
        return;
    }
    FILE* fprs = fopen(hdr.prs_name, "rb+");
    if (!fprs) {
        printf("Файл спецификаций '%s' не открыт.\n", hdr.prs_name);
        fclose(f);
        return;
    }
    PRSHeader hprs;
    if (!read_prs_header(fprs, &hprs)) {
        printf("Ошибка заголовка .prs\n");
        fclose(fprs);
        fclose(f);
        return;
    }
    if (is_open) {
        fclose(prd_file);
        fclose(prs_file);
    }
    prd_file = f;
    prs_file = fprs;
    prd_header = hdr;
    prs_header = hprs;
    is_open = 1;
    printf("Файлы открыты.\n");
}

void cmd_input_component(char* args) {
    char name[256], type_str[20];
    if (sscanf(args, "%[^,], %19s", name, type_str) != 2) {
        printf("Использование: Input (имя компонента, тип)\n");
        return;
    }

    char* p = name;
    while (*p == ' ') p++;
    char* q = name + strlen(name) - 1;
    while (q > name && (*q == ' ' || *q == ',')) q--;
    *(q + 1) = '\0';
    strcpy(name, p);

    ComponentType type;
    if (!string_to_type(type_str, &type)) {
        printf("Неверный тип. Допустимы: Изделие, Узел, Деталь.\n");
        return;
    }
    if (find_component(name, 0) != -1) {
        printf("Компонент с таким именем уже существует.\n");
        return;
    }


    int32_t new_offset = prd_header.free;
    if (new_offset == -1) {
        fseek(prd_file, 0, SEEK_END);
        new_offset = ftell(prd_file);
    }
    write_prd_entry(prd_file, new_offset, ACTIVE, -1, -1, type, name);

    if (prd_header.free == new_offset) {
        int entry_size = 1 + 4 + 4 + 1 + prd_header.data_len;
        prd_header.free = new_offset + entry_size;
    }
    write_prd_header(prd_file, &prd_header);

    rebuild_component_list();
    printf("Компонент '%s' добавлен.\n", name);
}

void cmd_input_spec(char* args) {
    char parent[256], child[256];
    if (sscanf(args, "%[^/]/%s", parent, child) != 2) {
        printf("Использование: Input (имя компонента/имя комплектующего)\n");
        return;
    }
    char* p = parent; while (*p == ' ') p++; strcpy(parent, p);
    p = child; while (*p == ' ') p++; strcpy(child, p);

    int32_t parent_off = find_component(parent, 1);
    if (parent_off == -1) {
        printf("Компонент '%s' не найден.\n", parent);
        return;
    }
    int8_t p_del;
    int32_t p_spec, p_next;
    ComponentType p_type;
    char p_name[MAX_NAME_LEN + 1];
    read_prd_entry(prd_file, parent_off, &p_del, &p_spec, &p_next, &p_type, p_name);
    if (p_type == TYPE_DETAIL) {
        printf("Деталь не может иметь спецификацию.\n");
        return;
    }
    int32_t child_off = find_component(child, 1);
    if (child_off == -1) {
        printf("Комплектующее '%s' не найдено.\n", child);
        return;
    }
    uint16_t count;
    printf("Введите кратность: ");
    if (scanf("%hu", &count) != 1) {
        clear_input_buffer();
        printf("Ошибка ввода.\n");
        return;
    }
    clear_input_buffer();
    add_spec_entry(parent_off, child_off, count);
    printf("Добавлено.\n");
}

void cmd_delete_component(char* args) {
    char name[256];
    if (sscanf(args, "%255s", name) != 1) {
        printf("Использование: Delete (имя компонента)\n");
        return;
    }
    int32_t off = find_component(name, 1);
    if (off == -1) {
        printf("Компонент не найден.\n");
        return;
    }
    if (has_references(off)) {
        printf("Ошибка: на компонент есть ссылки.\n");
        return;
    }
    int8_t deleted;
    int32_t spec_first, next;
    ComponentType type;
    char ename[MAX_NAME_LEN + 1];
    read_prd_entry(prd_file, off, &deleted, &spec_first, &next, &type, ename);
    write_prd_entry(prd_file, off, DELETED, spec_first, next, type, ename);

    int32_t spec_curr = spec_first;
    while (spec_curr != -1) {
        int8_t d;
        int32_t comp, nxt;
        uint16_t cnt;
        read_prs_entry(prs_file, spec_curr, &d, &comp, &cnt, &nxt);
        write_prs_entry(prs_file, spec_curr, DELETED, comp, cnt, nxt);
        spec_curr = nxt;
    }
    rebuild_component_list();
    printf("Компонент '%s' и его спецификация удалены логически.\n", name);
}

void cmd_delete_spec(char* args) {
    char parent[256], child[256];
    if (sscanf(args, "%[^/]/%s", parent, child) != 2) {
        printf("Использование: Delete (имя компонента/имя комплектующего)\n");
        return;
    }
    char* p = parent; while (*p == ' ') p++; strcpy(parent, p);
    p = child; while (*p == ' ') p++; strcpy(child, p);

    int32_t parent_off = find_component(parent, 1);
    if (parent_off == -1) {
        printf("Компонент '%s' не найден.\n", parent);
        return;
    }
    int8_t p_del;
    int32_t p_spec, p_next;
    ComponentType p_type;
    char p_name[MAX_NAME_LEN + 1];
    read_prd_entry(prd_file, parent_off, &p_del, &p_spec, &p_next, &p_type, p_name);
    if (p_type == TYPE_DETAIL) {
        printf("Деталь не имеет спецификации.\n");
        return;
    }
    int32_t child_off = find_component(child, 1);
    if (child_off == -1) {
        printf("Комплектующее '%s' не найдено.\n", child);
        return;
    }
    int32_t spec_curr = p_spec;
    while (spec_curr != -1) {
        int8_t d;
        int32_t comp, nxt;
        uint16_t cnt;
        read_prs_entry(prs_file, spec_curr, &d, &comp, &cnt, &nxt);
        if (comp == child_off) {
            write_prs_entry(prs_file, spec_curr, DELETED, comp, cnt, nxt);
            printf("Комплектующее удалено из спецификации.\n");
            return;
        }
        spec_curr = nxt;
    }
    printf("Комплектующее не найдено в спецификации.\n");
}

void cmd_restore(char* args) {
    if (strcmp(args, "*") == 0) restore_all();
    else restore_component_by_name(args);
}

void cmd_truncate() {
    truncate_files();
}

void cmd_print(char* args) {
    if (strcmp(args, "*") == 0) print_all_components();
    else print_component(args);
}

void cmd_help(char* args) {
    FILE* out = stdout;
    if (args[0] != '\0') {
        out = fopen(args, "w");
        if (!out) {
            printf("Ошибка создания файла справки.\n");
            return;
        }
    }
    fprintf(out, "Список команд:\n");
    fprintf(out, "Create имя_файла макс_длина [имя_файла_спецификаций]\n");
    fprintf(out, "Open имя_файла\n");
    fprintf(out, "Input (имя компонента, тип)  тип: Изделие/Узел/Деталь\n");
    fprintf(out, "Input (имя компонента/имя комплектующего)\n");
    fprintf(out, "Delete (имя компонента)\n");
    fprintf(out, "Delete (имя компонента/имя комплектующего)\n");
    fprintf(out, "Restore (имя компонента)\n");
    fprintf(out, "Restore (*)\n");
    fprintf(out, "Truncate\n");
    fprintf(out, "Print (имя компонента)\n");
    fprintf(out, "Print (*)\n");
    fprintf(out, "Help [имя_файла]\n");
    fprintf(out, "Exit\n");
    if (out != stdout) fclose(out);
}


int main() {
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
    char cmd_line[MAX_CMD_LEN];
    printf("Многосвязные структуры. Введите Help.\n");
    while (1) {
        printf("PS> ");
        if (!fgets(cmd_line, sizeof(cmd_line), stdin)) break;
        cmd_line[strcspn(cmd_line, "\n")] = '\0';
        if (strlen(cmd_line) == 0) continue;
        char cmd[20] = "";
        char args[MAX_CMD_LEN] = "";
        sscanf(cmd_line, "%19s", cmd);
        char* space = strchr(cmd_line, ' ');
        if (space) strcpy(args, space + 1);
        if (strcmp(cmd, "Create") == 0) cmd_create(args);
        else if (strcmp(cmd, "Open") == 0) cmd_open(args);
        else if (strcmp(cmd, "Input") == 0) {
            if (!is_open) { printf("Файл не открыт.\n"); continue; }
            if (strchr(args, '/')) cmd_input_spec(args);
            else cmd_input_component(args);
        }
        else if (strcmp(cmd, "Delete") == 0) {
            if (!is_open) { printf("Файл не открыт.\n"); continue; }
            if (strchr(args, '/')) cmd_delete_spec(args);
            else cmd_delete_component(args);
        }
        else if (strcmp(cmd, "Restore") == 0) {
            if (!is_open) { printf("Файл не открыт.\n"); continue; }
            cmd_restore(args);
        }
        else if (strcmp(cmd, "Truncate") == 0) {
            if (!is_open) { printf("Файл не открыт.\n"); continue; }
            cmd_truncate();
        }
        else if (strcmp(cmd, "Print") == 0) {
            if (!is_open) { printf("Файл не открыт.\n"); continue; }
            cmd_print(args);
        }
        else if (strcmp(cmd, "Help") == 0) cmd_help(args);
        else if (strcmp(cmd, "Exit") == 0) {
            if (is_open) { fclose(prd_file); fclose(prs_file); is_open = 0; }
            printf("Выход.\n");
            break;
        }
        else printf("Неизвестная команда.\n");
    }
    return 0;
}