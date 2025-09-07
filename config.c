#include "config.h"

/* Variable Declarations */

uint8_t memory[4096];
uint8_t registers[16];
uint8_t font_val[5*16];
uint8_t pixel_buffer[WIDTH*HEIGHT];
uint32_t rgba_buffer[WIDTH*HEIGHT];
uint16_t stack[16];
uint8_t delay_timer;
uint8_t sound_timer;
uint16_t PC;
uint16_t I;
Sint8 stack_top;
SDL_Keycode CHIP8_KeyboardMapping[16];
const bool* keyboard_state;
SDL_Scancode requested_scancode;
bool key_pressed;
bool key_pressed_mem[16];
bool key_released_mem[16];
bool exit_flag;
bool key_captured;
bool PreClean_KeyMem;
bool display_updated;
#if SCHIP_CONFIG
bool res_flag;
#endif

// Requested Instructions per Second (IPS) - May be Configurable
#define CHIP8_IPS 700

/* Function Prototypes*/
#if SCHIP_CONFIG
uint32_t BitBloat(uint32_t byte);
#endif

/* Function Definitions */

// Initialize CHIP8 Emulation Parameters
void CHIP8_Init(){
    //Initialization of requirements - memory size 4kb or 4096 bytes
    memset(&memory, 0, sizeof(memory));

    // Registers
    memset(&registers, 0, sizeof(registers));

    //Font Sprites for memory
    uint8_t fonts[5*16] = {  0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
                                0x20, 0x60, 0x20, 0x20, 0x70, // 1
                                0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
                                0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
                                0x90, 0x90, 0xF0, 0x10, 0x10, // 4
                                0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
                                0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
                                0xF0, 0x10, 0x20, 0x40, 0x40, // 7
                                0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
                                0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
                                0xF0, 0x90, 0xF0, 0x90, 0x90, // A
                                0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
                                0xF0, 0x80, 0x80, 0x80, 0xF0, // C
                                0xE0, 0x90, 0x90, 0x90, 0xE0, // D
                                0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
                                0xF0, 0x80, 0xF0, 0x80, 0x80  // F 
                            };
    memcpy(&memory[0x50], &fonts, sizeof(fonts));


    // Display buffer
    memset(&pixel_buffer, 0, sizeof(pixel_buffer));
    memset(&rgba_buffer, 0, sizeof(rgba_buffer));

    // Stack
    memset(&stack, 0, sizeof(stack));

    // Delay Timer
    delay_timer = 0;

    // Sound Timer
    sound_timer = 0;

    // Program Counter
    PC = 0x200;

    //Index Register
    I = 0;

    // For stack operations
    stack_top = -1;

    // Keyboard mapping table to be used in CHIP8-SDL Communication
    
    SDL_Keycode Loc_Keybinds[16] = {
        SDLK_X, // 0
        SDLK_1, // 1
        SDLK_2, // 2
        SDLK_3, // 3
        SDLK_Q, // 4
        SDLK_W, // 5
        SDLK_E, // 6
        SDLK_A, // 7
        SDLK_S, // 8
        SDLK_D, // 9
        SDLK_Z, // A
        SDLK_C, // B
        SDLK_4, // C
        SDLK_R, // D
        SDLK_F, // E
        SDLK_V  // F
    };
    memcpy(&CHIP8_KeyboardMapping, &Loc_Keybinds, sizeof(Loc_Keybinds));

    // Keyboard state and requested key conversion variable
    keyboard_state = 0;
    requested_scancode = 0;

    // Fx0A specific variables 
    key_pressed = false;
    memset(&key_pressed_mem, 0, sizeof(key_pressed_mem));
    memset(&key_released_mem, 0, sizeof(key_released_mem));
    exit_flag = false;
    key_captured = false;
    PreClean_KeyMem = true;
    display_updated = false;

    #if SCHIP_CONFIG
    res_flag = false;
    #endif
}

void push(uint16_t val ,uint16_t stack[16]){

    if(stack_top < 15){
        stack_top++;
        stack[stack_top] = val;
    }

    }

uint16_t pop(uint16_t stack[16]){

    if(stack_top >= 0){
        uint16_t result = stack[stack_top];
        stack_top--;
        return result;
    }
    else
        return 0;

    }

void CHIP8_loop(SDL_Renderer* renderer, SDL_Event event, SDL_Texture* texture, SDL_FRect dest){
        // Can be made configurable
        for(int ipf = 0; ipf < 11; ipf++){
        /* Fetch */  

        //Combine into a 2 byte instruction
        uint16_t read_instruction = ((uint16_t) memory[PC] << 8) | memory[PC+1];
        PC += 2;

        /* Decode */

        // First Nibble
        #define FIRST_NIBBLE  (uint8_t)((read_instruction & 0xF000) >> 12)
        // Second Nibble
        #define SECOND_NIBBLE (uint8_t)((read_instruction & 0x0F00) >> 8)
        // Third Nibble
        #define THIRD_NIBBLE (uint8_t)((read_instruction & 0x00F0) >> 4)
        // Fourth Nibble
        #define FOURTH_NIBBLE (uint8_t)((read_instruction & 0x000F))
        // Second byte
        #define SECOND_BYTE (uint8_t)((read_instruction & 0x00FF))
        // Second, third and fourth nibble
        #define SEC_TRI_FOUR_NIBBLES (uint16_t)((read_instruction & 0x0FFF))

        /* For Debug Purposes */

        // First Nibble
        uint8_t First_Nibble =  (uint8_t)((read_instruction & 0xF000) >> 12);
        // Second Nibble
        uint8_t Second_Nibble =  (uint8_t)((read_instruction & 0x0F00) >> 8);
        // Third Nibble
        uint8_t Third_Nibble = (uint8_t)((read_instruction & 0x00F0) >> 4);
        // Fourth Nibble
        uint8_t Fourth_Nibble = (uint8_t)((read_instruction & 0x000F));
        // Second byte
        uint8_t Second_Byte = (uint8_t)((read_instruction & 0x00FF));
        // Second, third and fourth nibble
        uint16_t Sec_Tri_Four_Bytes = (uint16_t)((read_instruction & 0x0FFF));


        switch(FIRST_NIBBLE){

        case 0x0:
            switch(SEC_TRI_FOUR_NIBBLES){
                case 0x0E0:
                    SDL_SetRenderDrawColor(renderer, 0x00, 0x00, 0x00, 0xff);
                    SDL_RenderClear(renderer);
                    SDL_RenderPresent(renderer);
                    memset(pixel_buffer, 0, sizeof(pixel_buffer));
                    break;
                case 0x0EE:
                    PC = pop(stack);
                    break;
                #if SCHIP_CONFIG
                case 0x0FE:
                    res_flag = false;
                    break;
                case 0x0FF:
                    res_flag = true;
                    break;
                #endif
            }
            break;
        case 0x1:
            PC = SEC_TRI_FOUR_NIBBLES;
            break;
        case 0x2:
            push(PC,stack);
            PC = SEC_TRI_FOUR_NIBBLES;
            break;
        case 0x3:
            if(registers[SECOND_NIBBLE] == SECOND_BYTE)
                PC += 2;
            break;
        case 0x4:
            if(registers[SECOND_NIBBLE] != SECOND_BYTE)
                PC += 2;
            break;
        case 0x5:
            if(registers[SECOND_NIBBLE] == registers[THIRD_NIBBLE])
                PC += 2;
            break;
        case 0x6:
            registers[SECOND_NIBBLE] = SECOND_BYTE;
            break;
        case 0x7:
            registers[SECOND_NIBBLE] += SECOND_BYTE;
            break;
        case 0x8:
            switch(FOURTH_NIBBLE){
                case 0x0:
                    registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE];
                    break;
                case 0x1:
                    registers[SECOND_NIBBLE] = registers[SECOND_NIBBLE] | registers[THIRD_NIBBLE];
                    #if !SCHIP_VF_RES
                    registers[0xF] = 0;
                    #endif
                    break;
                case 0x2:
                    registers[SECOND_NIBBLE] = registers[SECOND_NIBBLE] & registers[THIRD_NIBBLE];
                    #if !SCHIP_VF_RES
                    registers[0xF] = 0;
                    #endif
                    break;
                case 0x3:
                    registers[SECOND_NIBBLE] ^= registers[THIRD_NIBBLE];
                    #if !SCHIP_VF_RES
                    registers[0xF] = 0;
                    #endif
                    break;
                case 0x4:
                    uint16_t sum = registers[SECOND_NIBBLE] + registers[THIRD_NIBBLE];
                    registers[SECOND_NIBBLE] = (uint8_t) sum;
                    registers[0xF] = (sum > UINT8_MAX) ? 1 : 0;      
                    break;
                case 0x5:
                    if(registers[THIRD_NIBBLE] > registers[SECOND_NIBBLE]){
                        registers[SECOND_NIBBLE] -= registers[THIRD_NIBBLE];
                        registers[0xF] = 0;
                    }
                    else{
                    registers[SECOND_NIBBLE] -= registers[THIRD_NIBBLE];
                    registers[0xF] = 1;
                    }
                    break;
                // Need to be configurable, VX = XY should be optional
                case 0x6:
                    #if SCHIP_SHIFT
                    if(registers[SECOND_NIBBLE] & 0b00000001){
                        registers[SECOND_NIBBLE] >>= 1;
                        registers[0xF] = 1;
                    }
                    else{
                        registers[SECOND_NIBBLE] >>= 1;
                        registers[0xF] = 0;
                    }
                    #else
                    if(registers[THIRD_NIBBLE] & 0b00000001){
                        registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE] >> 1;
                        registers[0xF] = 1;
                    }
                    else{
                        registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE] >> 1;
                        registers[0xF] = 0;
                    }
                    #endif
                    break;
                    
                case 0x7:
                    if(registers[SECOND_NIBBLE] > registers[THIRD_NIBBLE]){
                        registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE] - registers[SECOND_NIBBLE];
                        registers[0xF] = 0;
                    }
                    else{
                        registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE] - registers[SECOND_NIBBLE];
                        registers[0xF] = 1;
                    }
                    
                    break;
                // Need to be configurable, VX = XY should be optional
                case 0xE:
                    #if SCHIP_SHIFT
                    if((registers[SECOND_NIBBLE] & 0b10000000) >> 7){
                        registers[SECOND_NIBBLE] <<= 1;
                        registers[0xF] = 1;
                    }
                    else{
                        registers[SECOND_NIBBLE] <<= 1;
                        registers[0xF] = 0;
                    }
                    #else
                    if((registers[THIRD_NIBBLE] & 0b10000000) >> 7){
                        registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE] << 1;
                        registers[0xF] = 1;
                    }
                    else{
                        registers[SECOND_NIBBLE] = registers[THIRD_NIBBLE] << 1;
                        registers[0xF] = 0;
                    }
                    #endif
                    break;
            }
            break;  
        case 0x9:
            if(registers[SECOND_NIBBLE] != registers[THIRD_NIBBLE])
                PC += 2;
            break;
        case 0xA:
            I = SEC_TRI_FOUR_NIBBLES;
            break;
        // Needs to be configurable, registers[0x0] or registers[SECOND_NIBBLE] - WIP
        case 0xB:
            #if SCHIP_JUMP
            PC = SEC_TRI_FOUR_NIBBLES + registers[SECOND_NIBBLE];
            #else
            PC = SEC_TRI_FOUR_NIBBLES + registers[0x0];
            #endif
            break;
        case 0xC:
            registers[SECOND_NIBBLE] = ((uint8_t)rand()) & SECOND_BYTE;
            break;
        case 0xD:
            #if SCHIP_CONFIG
            if(res_flag){
            switch(FOURTH_NIBBLE){

                uint8_t Loc_X, Loc_Y, Loc_collusion, Loc_same_row_flag;
                case 0x0:
                Loc_X = (registers[SECOND_NIBBLE] & (WIDTH - 1));
                Loc_Y = (registers[THIRD_NIBBLE] & (HEIGHT - 1));
                Loc_collusion = 0;
                Loc_same_row_flag = false;

                for(int row = 0; row < 16; row++){
            
                    Loc_same_row_flag = false;
                    uint16_t Loc_sprite = ((uint16_t) memory[I + row * 2] << 8 ) | memory[I + row * 2 + 1];
                    for(int col = 0; col < 16; col++){
                        uint8_t Loc_bit = (Loc_sprite >> (15 - col)) & 1;
                        if(Loc_bit){
                            pixel_buffer[(Loc_X + col) + (Loc_Y + row)*WIDTH] ^= Loc_bit;
                            if(!pixel_buffer[(Loc_X + col) + (Loc_Y + row)*WIDTH] && !Loc_same_row_flag){
                                Loc_collusion++;
                                Loc_same_row_flag = true;
                            }
                        }
                        if(Loc_X + col == WIDTH - 1)
                            break; 
                    }
                    if(Loc_Y + row == HEIGHT - 1)
                        break; 
                }
                registers[0xF] = Loc_collusion;
                break;

                default:
                Loc_X = (registers[SECOND_NIBBLE] & (WIDTH - 1));
                Loc_Y = (registers[THIRD_NIBBLE] & (HEIGHT - 1));
                Loc_collusion = 0;
                Loc_same_row_flag = false;
                for(int row = 0; row < FOURTH_NIBBLE; row++){

                    Loc_same_row_flag = false;
                    uint8_t Loc_sprite = memory[I + row];
                    for(int col = 0; col < 8; col++){
                        uint8_t Loc_bit = (Loc_sprite >> (7 - col)) & 1;
                        if(Loc_bit){
                           pixel_buffer[(Loc_X + col) + (Loc_Y + row)*WIDTH] ^= Loc_bit;
                           if(!pixel_buffer[(Loc_X + col) + (Loc_Y + row)*WIDTH] && !Loc_same_row_flag){
                           Loc_collusion++;
                           Loc_same_row_flag = true;
                           }
                        }
                        if(Loc_X + col == WIDTH - 1)
                            break;  
                    }
                    if(Loc_Y + row == HEIGHT - 1)
                            break;
                }
                
                break;
                
            }
            }
            else{
                uint8_t Loc_offset = 16 - 2 * (registers[SECOND_NIBBLE] & 0x07);
                uint8_t Loc_X = (registers[SECOND_NIBBLE] * 2) & 0x70;
                uint8_t Loc_Y = (registers[THIRD_NIBBLE]* 2) & 0x3E;
                uint8_t Loc_collusion_flag = false;
                uint8_t Loc_N;
                (FOURTH_NIBBLE == 0) ? (Loc_N = 16) : (Loc_N = FOURTH_NIBBLE);
                for(int row = 0; row < Loc_N; row++){
                    uint8_t Loc_sprite = memory[I + row];
                    uint32_t Loc_sprite_bloated = BitBloat((uint32_t) Loc_sprite) << Loc_offset;
                    for(int col = 0; col < 32; col++){
                        uint8_t Loc_bit = (uint8_t) (Loc_sprite_bloated >> (31 - col)) & 1;
                        if(Loc_bit){
                            pixel_buffer[(Loc_X + col) + (Loc_Y + row*2)*WIDTH] ^= Loc_bit;
                            pixel_buffer[(Loc_X + col) + (Loc_Y + row*2 + 1)*WIDTH] = pixel_buffer[(Loc_X + col) + (Loc_Y + row*2)*WIDTH];

                            if(!pixel_buffer[(Loc_X + col) + (Loc_Y + row*2)*WIDTH]) Loc_collusion_flag = true;
                        }
                        if(Loc_X + col == WIDTH - 1)
                            break;                    
                    
                    }
                    if(Loc_Y + row * 2 == HEIGHT - 2)
                        break;


                }
                registers[0xF] = Loc_collusion_flag;
            }

            for(uint16_t i = 0; i < sizeof(pixel_buffer);i++){
                    rgba_buffer[i] = pixel_buffer[i] ? 0xFFFFFFFF : 0xFF000000;}
                
            display_updated = true;
            break;
            #else
                // Default and ONLY draw operation for CHIP8. May need split of .c files or careful switch placing
                uint8_t Loc_X = (registers[SECOND_NIBBLE] & (WIDTH - 1));
                uint8_t Loc_Y = (registers[THIRD_NIBBLE] & (HEIGHT - 1));
                registers[0xF] = 0;
                int Loc_c = 0;

                for(int i = 0; i < FOURTH_NIBBLE; i++){

                    uint8_t Loc_sprite = memory[I+i];
                    for(int c = 0; c < 8; c++){
                    uint8_t Loc_bit = (Loc_sprite >> (7 - c)) & 1;
                    if(Loc_bit & pixel_buffer[(Loc_X + c) + (Loc_Y + i)*WIDTH]){
                        pixel_buffer[(Loc_X + c) + (Loc_Y + i)*64] = 0;
                        registers[0xF] = 1;
                    }
                    else if(Loc_bit & !pixel_buffer[(Loc_X + c) + (Loc_Y + i)*WIDTH])
                        pixel_buffer[(Loc_X + c) + (Loc_Y + i)*64] = 1;

                    if(Loc_X + c == WIDTH - 1)
                        break;
                    }

                    if(Loc_Y + i == HEIGHT - 1)
                        break;
                    }

                for(uint16_t i = 0; i < sizeof(pixel_buffer);i++){
                    rgba_buffer[i] = pixel_buffer[i] ? 0xFFFFFFFF : 0xFF000000;

                }
                display_updated = true;
            break;
            #endif
        case 0xE:
            switch(SECOND_BYTE){
            case 0x9E:
                keyboard_state = SDL_GetKeyboardState(NULL);
                requested_scancode = SDL_GetScancodeFromKey(CHIP8_KeyboardMapping[registers[SECOND_NIBBLE]], NULL);
                if(keyboard_state[requested_scancode])
                    PC += 2;
                break;
            case 0xA1:
                keyboard_state = SDL_GetKeyboardState(NULL);
                requested_scancode = SDL_GetScancodeFromKey(CHIP8_KeyboardMapping[registers[SECOND_NIBBLE]], NULL);
                if(!keyboard_state[requested_scancode])
                    PC += 2;
                break;
            }
            break; 

        case 0xF:
            switch (SECOND_BYTE)
            {
            case 0x07:
                registers[SECOND_NIBBLE] = delay_timer;
                break;
            // Need Debug
            case 0x0A:
                {
                    if(PreClean_KeyMem){
                        memset(&key_pressed_mem, 0, 16);
                        memset(&key_released_mem, 0, 16);
                        PreClean_KeyMem = false;
                    }

                    bool opcode_success = false;
                    for(int i = 0; i < 16; i++){
                        if(key_pressed_mem[i] && key_released_mem[i]){
                            opcode_success = true;
                            break;
                        }
                    }
                    
                    if(opcode_success){
                        PreClean_KeyMem = true;
                        break;
                    }
                    else{
                        PC -= 2;
                        break;
                    }
                }
            case 0x15:
                delay_timer = registers[SECOND_NIBBLE];
                break;
            case 0x18:
                sound_timer = registers[SECOND_NIBBLE];
                break;
            case 0x1E:
                I += registers[SECOND_NIBBLE];
                break;
            case 0x29:
                I = 0x50 + (registers[SECOND_NIBBLE] & 0x0F) * 5;
                break;
            case 0x33:
                memory[I] = registers[SECOND_NIBBLE] / 100;
                memory[I+1] = (registers[SECOND_NIBBLE] % 100) / 10;
                memory[I+2] = (registers[SECOND_NIBBLE]) % 10;
                break;
            // Needs to be configurable, I should be incremented to I+X+1
            case 0x55:
                for(int i = 0; i <= SECOND_NIBBLE; i++){
                    #if SCHIP_MEMORY
                    memory[I+i] = registers[i];
                    #else
                    memory[I] = registers[i];
                    I++;
                    #endif
                }
                break;
            // Needs to be configurable, I should be incremented to I+X+1
            case 0x65:
                for(int i = 0; i <= SECOND_NIBBLE; i++){
                    #if SCHIP_MEMORY
                    registers[i] = memory[I+i];
                    #else
                    registers[i] = memory[I];
                    I++;
                    #endif
                }
                break;
            }
            break;        
        }
    
        }
    }

uint64_t getTime_ms(){
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC,&time);
    return (time.tv_sec) * 1000ULL + time.tv_nsec / 1000000ULL;
}

void CHIP8_Shutdown(SDL_Renderer* renderer, SDL_Window* window){

    
    SDL_Log("SDL3 Shutdown");

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_Delay(1);

}

int map_key(SDL_Keycode sdl_key) {
    switch (sdl_key) {
        case SDLK_1: return 0x1;
        case SDLK_2: return 0x2;
        case SDLK_3: return 0x3;
        case SDLK_4: return 0xC;
        case SDLK_Q: return 0x4;
        case SDLK_W: return 0x5;
        case SDLK_E: return 0x6;
        case SDLK_R: return 0xD;
        case SDLK_A: return 0x7;
        case SDLK_S: return 0x8;
        case SDLK_D: return 0x9;
        case SDLK_F: return 0xE;
        case SDLK_Z: return 0xA;
        case SDLK_X: return 0x0;
        case SDLK_C: return 0xB;
        case SDLK_V: return 0xF;
        default: return -1;
    }
}

void Load_File(const char* filename){
    FILE* rom = fopen(filename,"rb");
    size_t BytesRead = fread(&memory[0x200],1, 4096-0x200,rom);
}

#if SCHIP_CONFIG

uint32_t BitBloat(uint32_t byte){
    if(byte == 0) return 0;
    byte = (byte << 4 | byte) & 0x0F0F;
	byte = (byte << 2 | byte) & 0x3333;
	byte = (byte << 1 | byte) & 0x5555;
    return byte << 1 | byte;
}
#endif