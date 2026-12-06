#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <string>
#include <string_view>

namespace brick_miner::corpus_program {
enum class Domain { octets, ascii, finite };

template<class Transform>
void file(const char *input,const char *output,Transform transform,Domain domain,std::size_t maximum,
          const char *finite_domain) {
  const auto raw=bulk::read<4096>(input);
  const bool allowed=raw.size()<=maximum &&
      (domain!=Domain::ascii || std::all_of(raw.begin(),raw.end(),[](unsigned char octet) { return octet<=127; })) &&
      (domain!=Domain::finite || QJsonDocument::fromJson(QByteArray(finite_domain)).array().contains(
          QString::fromLatin1(QByteArray::fromStdString(raw).toHex())));
  if (!allowed)
    throw std::invalid_argument("program_input_outside_reviewed_domain");
  const auto transformed=transform(std::string_view(raw));
  if (transformed.size()>4096)
    throw std::invalid_argument("program_output_outside_bound");
  const auto result=QByteArray::fromStdString(transformed).toHex();
  bulk::output_json(output,"\""+result.toStdString()+"\"\n");
}
} // namespace brick_miner::corpus_program
