#include "xpath-input.hpp"
#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringDecoder>
#include <QXmlStreamReader>
#include <pugixml.hpp>
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace xpath_pilot;

QByteArray from_hex(const QJsonValue &value) {
  if (!value.isString())
    throw std::invalid_argument("Expected byte string");
  const auto hex = value.toString().toLatin1();
  const auto data = QByteArray::fromHex(hex);
  if (data.toHex() != hex)
    throw std::invalid_argument("Expected canonical lowercase hex");
  return data;
}

bool utf8(const QByteArray &data) {
  QStringDecoder decode(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
  const QString decoded = decode(data);
  return !decode.hasError();
}

const char *selector_status(const QByteArray &document, const QByteArray &xpath,
                            bool elements_only, QJsonValue &selected_count) {
  if (xpath.size() > qsizetype(selector_limit))
    return "selector_limit";
  if (xpath.contains('\0'))
    return "selector_nul";
  if (!utf8(xpath))
    return "selector_utf8";
  pugi::xpath_query query;
  try {
    query = pugi::xpath_query(xpath.constData());
  } catch (const pugi::xpath_exception &) {
    return "selector_syntax";
  }
  if (query.return_type() != pugi::xpath_type_node_set)
    return "selector_result_type";
  if (document.size() > qsizetype(document_limit))
    return "document_limit";
  if (document.contains('\0'))
    return "document_nul";
  if (!utf8(document))
    return "document_utf8";

  QXmlStreamReader stream(document);
  while (!stream.atEnd()) {
    const auto token = stream.readNext();
    if (token == QXmlStreamReader::DTD)
      return "document_dtd";
    if (token == QXmlStreamReader::StartDocument && !stream.documentEncoding().empty() &&
        stream.documentEncoding().compare(QLatin1StringView("UTF-8"), Qt::CaseInsensitive) != 0)
      return "document_encoding";
  }
  if (stream.hasError())
    return "document_xml";

  pugi::xml_document parsed;
  if (!parsed.load_buffer(document.constData(), std::size_t(document.size()), pugi::parse_default,
                          pugi::encoding_utf8))
    return "upstream_parse_refusal";
  const auto selected = query.evaluate_node_set(parsed);
  selected_count = qint64(selected.size());
  if (elements_only && std::any_of(selected.begin(), selected.end(), [](const auto &item) {
        return item.node().type() != pugi::node_element;
      }))
    return "non_element_result";
  return "accepted";
}

QString sha(const QByteArray &data) {
  return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}
} // namespace

int main(int argc, char **argv) try {
  const std::string scope = argc == 2 ? argv[1] : "";
  if (scope != "node_set" && scope != "element_nodes")
    throw std::invalid_argument("Usage: v5-xpath-input node_set|element_nodes");
  const auto request_limit = 2 * (document_limit + selector_limit) + 512;
  QByteArray input(qsizetype(request_limit + 1), '\0');
  std::cin.read(input.data(), std::streamsize(input.size()));
  if (!std::cin.eof() || std::cin.bad())
    throw std::invalid_argument("Snapshot input exceeds transport limit");
  input.resize(qsizetype(std::cin.gcount()));
  const auto request = QJsonDocument::fromJson(input).object();
  if (request.size() != 2)
    throw std::invalid_argument("Expected exact snapshot request");
  const auto document = from_hex(request["document_hex"]), xpath = from_hex(request["selector_hex"]);
  QJsonValue count;
  const auto status = selector_status(document, xpath, scope == "element_nodes", count);
  const QJsonObject receipt{{"status", status}, {"document_sha256", sha(document)},
      {"selector_sha256", sha(xpath)}, {"document_bytes", document.size()}, {"selected_count", count}};
  std::cout << QJsonDocument(receipt).toJson(QJsonDocument::Compact).toStdString() << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
