/* Optional VR entry points are not part of the standalone HID service probe. */
int vr_first_person(void){return 0;}
void vr_set_first_person(int on){(void)on;}
void vr_recenter(void){}
