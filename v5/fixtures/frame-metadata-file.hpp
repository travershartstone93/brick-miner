#include <QSaveFile>
#include <array>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace brick_miner {
inline std::string frame_result_json(FrameExtent output, std::string_view unit) {
  std::string text = "{\"status\":\"";
  switch (output.status) {
  case FrameExtentStatus::known:
    text += "known\",\"bytes\":" + std::to_string(output.bytes);
    break;
  case FrameExtentStatus::unknown:
    text += "unknown\"";
    break;
  case FrameExtentStatus::invalid:
    text += "invalid\"";
    break;
  }
  text += ",\"unit\":\"";
  text += unit;
  return text + "\"}\n";
}

template <class Observe>
void write_first_frame_metadata(const char *input, const char *destination,
                                Observe observe, std::string_view unit) {
  std::ifstream source(input,std::ios::binary);
  if (!source)
    throw std::runtime_error("Cannot open frame input");
  std::array<unsigned char,frame_probe_max_bytes + 1> storage{};
  source.read(reinterpret_cast<char *>(storage.data()),storage.size());
  if (source.bad() || (!source.eof() && source.fail()))
    throw std::runtime_error("Cannot read frame input");
  const auto contents = std::span<const unsigned char>(storage.data(),static_cast<std::size_t>(source.gcount()));
  const auto result = inspect_first_standard_frame(contents,observe);
  if (!result)
    throw std::runtime_error("Frame input is outside the reviewed domain");
  const auto text = frame_result_json(*result,unit);
  QSaveFile out(QString::fromUtf8(destination));
  if (!out.open(QIODevice::WriteOnly) ||
      out.write(text.data(),text.size()) != static_cast<qint64>(text.size()) || !out.commit())
    throw std::runtime_error("Cannot publish frame metadata");
}

inline void zstd_frame_declared_size(const char *input, const char *output) {
  write_first_frame_metadata(input,output,DeclaredFrameSize{},"declared_uncompressed_bytes");
}

inline void zstd_frame_compressed_extent(const char *input, const char *output) {
  write_first_frame_metadata(input,output,CompressedFrameExtent{},"compressed_first_frame_bytes");
}
} // namespace brick_miner
