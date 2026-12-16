/* Only this literal varies in the code section. It is encoded as a
   single signed LEB byte, checked and replaced by the emitter. */
unsigned run_bytes(unsigned size,unsigned op);
unsigned run(unsigned size) { return run_bytes(size,47); }
