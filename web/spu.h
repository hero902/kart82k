extern volatile u16 spu_regs[256];
void spu_key_on(u32 voices);
void spu_key_off(u32 voices);
void spu_step(void);

#define SPU(a)     spu_regs[(a) / 2]
#define KEY_ON(m)  spu_key_on(m)
#define KEY_OFF(m) spu_key_off(m)
