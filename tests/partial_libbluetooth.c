/* A libbluetooth.so.3 that exports ba2str and nothing else of the BlueZ API
 * OpenZen uses: loading it must leave Classic Bluetooth unavailable. */
int ba2str(const void* ba, char* str)
{
  (void)ba;
  str[0] = '\0';
  return 0;
}
