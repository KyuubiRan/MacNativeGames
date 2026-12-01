/* Camera settings belong to input, independently of cheat switches and raw controller/motion samples. */
#include <ctype.h>
static _Atomic int turnSensitivityAvailable;
static _Atomic int turnSensitivityValues[RUNTIME_TURN_COUNT]={10,10};
static _Atomic uint32_t turnSensitivityWords[RUNTIME_TURN_COUNT]={0x3f800000,0x3f800000};
static pthread_once_t turnSensitivityOnce=PTHREAD_ONCE_INIT;
static const char *const turnSensitivityFiles[RUNTIME_TURN_COUNT]={"turn-stick-sensitivity.txt","turn-gyro-sensitivity.txt"};
static int turn_sensitivity_parse(const char *text){
    if(!text||strlen(text)>=63)return 0;
    char *end;double value=strtod(text,&end);
    if(end==text||!isfinite(value)||value<0.5||value>5.0)return 0;
    while(isspace((unsigned char)*end))end++;
    if(*end)return 0;
    double tenths=value*10.0;int rounded=(int)lround(tenths);
    return fabs(tenths-rounded)<1e-8?rounded:0;
}
static void turn_sensitivity_store(int source,int tenths){
    float multiplier=tenths/10.0f;uint32_t bits;memcpy(&bits,&multiplier,4);
    atomic_store_explicit(&turnSensitivityWords[source],bits,memory_order_release);
    atomic_store(&turnSensitivityValues[source],tenths);
}
static void turn_sensitivity_load(void){
    for(int i=0;i<RUNTIME_TURN_COUNT;i++){
        char text[64];int value=10;
        if(runtime_setting_word(turnSensitivityFiles[i],text,sizeof text)){
            int parsed=turn_sensitivity_parse(text);
            if(parsed)value=parsed;
            else fprintf(stderr,"[totk-input] invalid %s; using1.0x\n",turnSensitivityFiles[i]);
        }
        turn_sensitivity_store(i,value);
    }
}
int runtime_turn_sensitivity(int source){
    if(source<0||source>=RUNTIME_TURN_COUNT)return 10;
    pthread_once(&turnSensitivityOnce,turn_sensitivity_load);
    return atomic_load(&turnSensitivityValues[source]);
}
void runtime_turn_sensitivity_set(int source,int tenths){
    if(source<0||source>=RUNTIME_TURN_COUNT||tenths<5||tenths>50)return;
    pthread_once(&turnSensitivityOnce,turn_sensitivity_load);
    turn_sensitivity_store(source,tenths);
    char word[16];snprintf(word,sizeof word,"%d.%d",tenths/10,tenths%10);
    runtime_setting_save(turnSensitivityFiles[source],word,"camera turn sensitivity");
}
int runtime_turn_sensitivity_available(void){return atomic_load(&turnSensitivityAvailable);}
void runtime_turn_sensitivity_available_set(int available){atomic_store(&turnSensitivityAvailable,!!available);}
const _Atomic uint32_t *runtime_turn_sensitivity_word(int source){
    if(source<0||source>=RUNTIME_TURN_COUNT)return NULL;
    pthread_once(&turnSensitivityOnce,turn_sensitivity_load);
    return &turnSensitivityWords[source];
}
