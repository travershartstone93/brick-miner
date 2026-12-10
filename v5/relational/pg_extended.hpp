#pragma once
// Included inside pgfiles after datum bounds and signed PostgreSQL type
// headers.
inline Datum network_value(const std::string &t, const std::string &input) {
  need(!input.empty() && input.size() <= 64, "address length");
  const auto slash = input.find('/');
  auto address = input.substr(0, slash);
  const bool ipv6 = address.find(':') != std::string::npos;
  const unsigned maximum = ipv6 ? 128 : 32;
  unsigned mask = maximum;
  if (slash != std::string::npos) {
    auto len = input.substr(slash + 1);
    need(!len.empty() && len.size() <= 3 &&
             len.find_first_not_of("0123456789") == len.npos,
         "prefix length");
    mask = std::stoul(len);
    need(mask <= maximum, "prefix range");
  }
  auto *x = owned<inet>();
  need(::inet_pton(ipv6 ? AF_INET6 : AF_INET, address.c_str(),
                   x->inet_data.ipaddr) == 1,
       "numeric address required");
  x->inet_data.family = ipv6 ? PGSQL_AF_INET6 : PGSQL_AF_INET;
  x->inet_data.bits = mask;
  if (t == "cidr")
    for (unsigned bit = mask; bit < maximum; ++bit)
      need(!(x->inet_data.ipaddr[bit / 8] & (0x80 >> (bit % 8))),
           "CIDR host bits");
  SET_INET_VARSIZE(x);
  return PointerGetDatum(x);
}
inline J network_output(const std::string &t, Datum d) {
  auto *x = reinterpret_cast<inet *>(DatumGetPointer(d));
  need(v5_pg_contains(x, VARHDRSZ + 2) && VARATT_IS_4B_U(x), "address header");
  bool ipv6 = ip_family(x) == PGSQL_AF_INET6;
  need(ipv6 || ip_family(x) == PGSQL_AF_INET, "address family");
  unsigned maximum = ipv6 ? 128 : 32;
  need(v5_pg_contains(x, VARHDRSZ + 2 + maximum / 8) && ip_bits(x) <= maximum,
       "address size");
  char buf[INET6_ADDRSTRLEN];
  need(::inet_ntop(ipv6 ? AF_INET6 : AF_INET, ip_addr(x), buf, sizeof(buf)) !=
           nullptr,
       "address output");
  auto str = std::string(buf);
  if (t == "cidr" || ip_bits(x) != maximum)
    str += "/" + std::to_string(ip_bits(x));
  return tag(t, str);
}
inline Datum bits_value(const std::string &s) {
  need(s.size() <= 512 && s.find_first_not_of("01") == s.npos,
       "bounded bit string required");
  auto size = VARBITTOTALLEN(s.size());
  auto *x = static_cast<VarBit *>(v5_pg_input(size));
  SET_VARSIZE(x, size);
  VARBITLEN(x) = s.size();
  for (std::size_t i = 0; i < s.size(); ++i)
    if (s[i] == '1')
      VARBITS(x)[i / 8] |= 0x80 >> (i % 8);
  return PointerGetDatum(x);
}
inline J bits_output(const std::string &t, Datum d) {
  auto *x = reinterpret_cast<VarBit *>(DatumGetPointer(d));
  need(v5_pg_contains(x, VARHDRSZ + VARBITHDRSZ) && VARATT_IS_4B_U(x),
       "bit string header");
  auto n = VARBITLEN(x);
  need(n >= 0 && n <= 8192 && v5_pg_contains(x, VARBITTOTALLEN(n)) &&
           VARSIZE(x) == VARBITTOTALLEN(n),
       "bit string length");
  std::string result(n, '0');
  for (int i = 0; i < n; ++i)
    if (VARBITS(x)[i / 8] & (0x80 >> (i % 8)))
      result[i] = '1';
  return tag(t, result);
}
inline Datum decimal_value(const std::string &s) {
  static const std::regex dec(R"((-?)([0-9]{1,12})(?:\.([0-9]{1,10}))?)");
  std::smatch m;
  need(s.size() <= 24 && std::regex_match(s, m, dec), "finite bounded decimal");
  auto integer = m[2].str(), frac = m[3].str();
  const auto scale = frac.size();
  integer.insert(0, (4 - integer.size() % 4) % 4, '0');
  frac.append((4 - frac.size() % 4) % 4, '0');
  int weight = static_cast<int>(integer.size() / 4) - 1;
  auto chars = integer + frac;
  std::vector<std::int16_t> limbs;
  for (std::size_t i = 0; i < chars.size(); i += 4)
    limbs.push_back(std::stoi(chars.substr(i, 4)));
  auto begin = limbs.begin();
  while (begin != limbs.end() && !*begin) {
    ++begin;
    --weight;
  }
  limbs.erase(limbs.begin(), begin);
  while (!limbs.empty() && !limbs.back())
    limbs.pop_back();
  auto size = 8 + limbs.size() * sizeof(std::int16_t);
  auto *a = static_cast<char *>(v5_pg_input(size));
  SET_VARSIZE(a, size);
  std::uint16_t head =
      scale | (!limbs.empty() && !m[1].str().empty() ? 0x4000 : 0);
  std::int16_t wt = limbs.empty() ? 0 : weight;
  std::memcpy(a + 4, &head, 2);
  std::memcpy(a + 6, &wt, 2);
  if (!limbs.empty())
    std::memcpy(a + 8, limbs.data(), limbs.size() * 2);
  return PointerGetDatum(a);
}
inline J decimal_output(Datum d) {
  auto *p = static_cast<const char *>(DatumGetPointer(d));
  need(v5_pg_contains(p, 6) && VARATT_IS_4B_U(p), "decimal header");
  auto size = VARSIZE(p);
  std::uint16_t h;
  std::memcpy(&h, p + 4, 2);
  need(size >= 6 && size <= 256 && v5_pg_contains(p, size) &&
           (h & 0xc000) != 0xc000,
       "finite decimal result");
  bool shortform = (h & 0xc000) == 0x8000;
  int offset = shortform ? 6 : 8;
  need(size >= offset && (size - offset) % 2 == 0, "decimal length");
  int scale = shortform ? ((h & 0x1f80) >> 7) : (h & 0x3fff);
  int weight;
  if (shortform)
    weight = (h & 0x40) ? (static_cast<int>(h & 0x3f) - 64)
                        : static_cast<int>(h & 0x3f);
  else {
    std::int16_t w;
    std::memcpy(&w, p + 6, 2);
    weight = w;
  }
  bool negative = shortform ? (h & 0x2000) : (h & 0x4000);
  need(scale <= 96 && std::abs(weight) <= 64, "decimal text limit");
  auto group = [&](int pos) {
    int idx = weight - pos;
    std::uint16_t v = 0;
    if (idx >= 0 && idx < (size - offset) / 2)
      std::memcpy(&v, p + offset + 2 * idx, 2);
    need(v < 10000, "decimal base");
    auto x = std::to_string(v);
    return std::string(4 - x.size(), '0') + x;
  };
  std::string before;
  for (int pos = std::max(weight, 0); pos >= 0; --pos)
    before += group(pos);
  auto first = before.find_first_not_of('0');
  before = first == before.npos ? "0" : before.substr(first);
  std::string frac;
  for (int pos = -1; static_cast<int>(frac.size()) < scale; --pos)
    frac += group(pos);
  frac.resize(scale);
  return tag("decimal",
             (negative ? "-" : "") + before + (scale ? "." + frac : ""));
}
