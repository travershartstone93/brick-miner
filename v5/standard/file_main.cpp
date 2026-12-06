extern "C" int unllm_standard_file_1(const char *, const char *);
int main(int argc, char **argv) {
  return argc == 3 ? unllm_standard_file_1(argv[1], argv[2]) : 2;
}
