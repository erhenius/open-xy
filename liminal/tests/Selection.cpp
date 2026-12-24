#if defined(NDEBUG)
#error Host checks require assertions
#endif
void testBar();
void testAux(bool);

int main(int argc, char**) {
#ifdef TEST_BAR
    testBar();
#endif
#ifdef TEST_AUX
    testAux(argc > 1);
#else
    (void)argc;
#endif
}
