#include <stdio.h>

void abrirbinario(char* ruta)
{
    FILE* f = fopen(ruta, "rb");
    if (f == NULL)
    {
        printf("error: el fichero no existe\n");
        return;
    }
    else
    {

        unsigned char buffer[4096];
        size_t bytes_leidos;

        while ((bytes_leidos = fread(buffer, 1, sizeof buffer, f)) > 0)
        {
            for (int i = 0; i < bytes_leidos; i++)
            {
                switch (buffer[i])
                {

                case 0x50:
                    printf("PUSH EAX\n");
                    break;
                case 0x51:
                    printf("PUSH ECX\n");
                    break;
                case 0x52:
                    printf("PUSH EDX\n");
                    break;
                case 0x53:
                    printf("PUSH EBX\n");
                    break;
                case 0x54:
                    printf("PUSH ESP\n");
                    break;
                case 0x55:
                    printf("PUSH EBP\n");
                    break;
                case 0x56:
                    printf("PUSH ESI\n");
                    break;
                case 0x57:
                    printf("PUSH EDI\n");
                    break;
                case 0x68:
                    printf("PUSH imm32\n");
                    break;
                case 0x6A:
                    printf("PUSH imm8\n");
                    break;
                case 0x58:
                    printf("POP EAX\n");
                    break;
                case 0x59:
                    printf("POP ECX\n");
                    break;
                case 0x5A:
                    printf("POP EDX\n");
                    break;
                case 0x5B:
                    printf("POP EBX\n");
                    break;
                case 0x5C:
                    printf("POP ESP\n");
                    break;
                case 0x5D:
                    printf("POP EBP\n");
                    break;
                case 0x5E:
                    printf("POP ESI\n");
                    break;
                case 0x5F:
                    printf("POP EDI\n");
                    break;
                case 0x40:
                    printf("INC EAX\n");
                    break;
                case 0x41:
                    printf("INC ECX\n");
                    break;
                case 0x42:
                    printf("INC EDX\n");
                    break;
                case 0x43:
                    printf("INC EBX\n");
                    break;
                case 0x44:
                    printf("INC ESP\n");
                    break;
                case 0x45:
                    printf("INC EBP\n");
                    break;
                case 0x46:
                    printf("INC ESI\n");
                    break;
                case 0x47:
                    printf("INC EDI\n");
                    break;
                case 0x48:
                    printf("DEC EAX\n");
                    break;
                case 0x49:
                    printf("DEC ECX\n");
                    break;
                case 0x4A:
                    printf("DEC EDX\n");
                    break;
                case 0x4B:
                    printf("DEC EBX\n");
                    break;
                case 0x4C:
                    printf("DEC ESP\n");
                    break;
                case 0x4D:
                    printf("DEC EBP\n");
                    break;
                case 0x4E:
                    printf("DEC ESI\n");
                    break;
                case 0x4F:
                    printf("DEC EDI\n");
                    break;
                case 0xE8:
                    printf("CALL rel32\n");
                    break;
                case 0xE9:
                    printf("JMP rel32\n");
                    break;
                case 0xEB:
                    printf("JMP rel8\n");
                    break;
                case 0xCC:
                    printf("INT3\n");
                    break;
                case 0xCD:
                    printf("INT imm8\n");
                    break;
                case 0x90:
                    printf("NOP\n");
                    break;
                case 0xC3:
                    printf("RET\n");
                    break;
                default:
                    printf("db 0x%02x\n", buffer[i]);
                    break;
                }
            }
        }

        if (ferror(f))
        {
            perror("Error al leer");
            fclose(f);
            return;
        }

        fclose(f);
    }
}

int main(int argc, char * argv[])
{

    if (argc != 2)
    {
        printf("error: uso muon <archivo binario>\n");
        return 1;
    }
    else
    {

        abrirbinario(argv[1]);
    }

    return 0;

}
