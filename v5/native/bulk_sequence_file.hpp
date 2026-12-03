#include <deque>
#include <vector>

namespace brick_miner::bulk_sequence {
using bulk_native::integer;
using bulk_native::require;
using bulk_native::tuple;

constexpr int max_size = 256;
constexpr int max_steps = 16;
enum class Operation { erase, insert, resize };

struct Step {
  int first, second, result_size, generation;
  QJsonArray projections;
};

inline int offset(const QJsonValue &wire, int receiver, int generation, int size) {
  const auto token = tuple(wire, 3);
  require(integer(token[0], 0, 255) == receiver &&
          integer(token[1], 0, INT_MAX) == generation, "sequence_foreign_or_stale_iterator");
  return integer(token[2], 0, size);
}

template<Operation operation>
class Request {
  int receiver_;
  std::vector<int> initial_;
  std::vector<Step> steps_;

  static void check_projections(const QJsonArray &projections, int size) {
    require(!projections.empty() && projections.size() <= max_size + 3, "sequence_projection_count");
    for (const auto &entry : projections) {
      const auto spec = entry.toObject();
      const auto kind = spec.value("kind").toString();
      const auto path = spec.value("path").toString();
      require(entry.isObject() && integer(spec.value("buffer"), 0, 0) == 0, "sequence_projection_receiver");
      if (kind == "buffer_element" && path == "element")
        (void)integer(spec.value("index"), 0, size - 1);
      else
        require((kind == "container_size" && path == "size") ||
                (kind == "container_empty" && path == "empty") ||
                (kind == "iterator_offset" && path == "return" && operation != Operation::resize),
                "sequence_unproved_projection");
    }
  }

public:
  explicit Request(const QJsonValue &wire) {
    const auto request = wire.toObject();
    const auto initial = request.value("initial");
    const auto steps = request.value("steps");
    require(wire.isObject() && initial.isArray() && initial.toArray().size() <= max_size &&
            steps.isArray() && !steps.toArray().empty() && steps.toArray().size() <= max_steps,
            "sequence_request_outside_domain");
    receiver_ = integer(request.value("receiver"), 0, 255);
    int generation = integer(request.value("generation"), 0, INT_MAX - max_steps);
    for (const auto &cell : initial.toArray())
      initial_.push_back(integer(cell, INT_MIN, INT_MAX));
    int size = int(initial_.size());
    for (const auto &encoded : steps.toArray()) {
      const auto record = encoded.toObject();
      require(encoded.isObject() && integer(record.value("receiver"), 0, 255) == receiver_ &&
              integer(record.value("generation"), 0, INT_MAX) == generation, "sequence_foreign_or_stale_receiver");
      const auto args = tuple(record.value("args"), 2);
      int first, second;
      if constexpr (operation == Operation::erase) {
        first = offset(args[0], receiver_, generation, size);
        second = offset(args[1], receiver_, generation, size);
        require(first <= second, "sequence_reversed_erase_range");
        size -= second - first;
      } else if constexpr (operation == Operation::insert) {
        first = offset(args[0], receiver_, generation, size);
        second = integer(args[1], INT_MIN, INT_MAX);
        require(size < max_size, "sequence_insert_exceeds_bound");
        ++size;
      } else {
        first = integer(args[0], 0, max_size);
        second = integer(args[1], INT_MIN, INT_MAX);
        size = first;
      }
      const auto projections = record.value("observe").toArray();
      check_projections(projections, size);
      ++generation;
      steps_.push_back({first, second, size, generation, projections});
    }
  }

  template<class Sequence>
  QJsonArray execute() const {
    Sequence data(initial_.begin(), initial_.end());
    QJsonArray results;
    for (const auto &step : steps_) {
      const int &value = step.second;
      int returned = 0;
      // Derive the scoped iterators from the current live object at the call.
      if constexpr (operation == Operation::erase) {
        const auto result = data.erase(data.cbegin() + step.first, data.cbegin() + step.second);
        returned = int(result - data.begin());
      } else if constexpr (operation == Operation::insert) {
        const auto result = data.insert(data.cbegin() + step.first, value);
        returned = int(result - data.begin());
      } else {
        data.resize(static_cast<typename Sequence::size_type>(step.first), value);
      }
      require(int(data.size()) == step.result_size && returned >= 0 && returned <= step.result_size,
              "sequence_result_outside_domain");

      QJsonArray values;
      for (const auto &entry : step.projections) {
        const auto spec = entry.toObject();
        const auto kind = spec.value("kind").toString();
        if (kind == "container_size") values.append(int(data.size()));
        else if (kind == "container_empty") values.append(data.empty());
        else if (kind == "iterator_offset") values.append(returned);
        else values.append(data[spec.value("index").toInt()]);
      }
      results.append(QJsonObject{{"receiver", receiver_}, {"generation", step.generation}, {"values", values}});
    }
    return results;
  }
};

template<class Validate,class Execute>
void file(const char *input, const char *output, Validate validate, Execute execute) {
  const auto raw = bulk::read<256*1024>(input);
  QJsonParseError error;
  const auto doc = QJsonDocument::fromJson(QByteArray::fromStdString(raw), &error);
  require(raw.find('\0') == raw.npos && error.error == QJsonParseError::NoError && doc.isArray(),
          "sequence_expected_json_batch");
  const auto requests = doc.array();
  require(!requests.empty() && requests.size() <= 64, "sequence_batch_size");
  for (const auto &request : requests)
    validate(request);
  QJsonArray result;
  for (const auto &request : requests)
    result.append(execute(request));
  bulk::output_json(output, QJsonDocument(result).toJson(QJsonDocument::Compact).toStdString() + "\n");
}

template<class Compare>
void check_includes(bulk_stdlib::Request<int> &request, Compare compare) {
  using namespace bulk_stdlib;
  request.check_call(Guard::two_ranges, Arithmetic::add, Arithmetic::multiply, false);
  for (int first : {0, 2})
    require(std::is_sorted(request.ptr<const int>(first), request.ptr<const int>(first + 1), compare),
            "sequence_includes_unsorted_range");
}
} // namespace brick_miner::bulk_sequence
