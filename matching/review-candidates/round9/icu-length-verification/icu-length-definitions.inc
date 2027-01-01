// Minimal verified methods; see README for ICU 71.1 source and license.
signed char IcuStringView::hasShortLength() const {
    return static_cast<short>(local.flags) >= 0;
}
signed char IcuStringView::isEmpty() const {
    return (static_cast<short>(local.flags) >> 5) == 0;
}
