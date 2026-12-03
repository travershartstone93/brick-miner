#include <algorithm>
#include <climits>
#include <functional>
#include <numeric>
#include <string>
#include <utility>

namespace brick_miner::bulk_stdlib {
using bulk_native::integer;
using bulk_native::require;
using bulk_native::tuple;
constexpr int max_cells=64;

enum class Guard {
  read, two_ranges, two_range_or_prefix, fold, pair_fold, iota, scan, difference,
  partition_pivot, sort_prefix, copy_sort_prefix, remove, remove_copy, replace, replace_copy,
  heap_pop, heap_sort, last_search, substring
};
enum class Arithmetic { add, subtract, multiply };

struct Cursor { int slot, index; };
struct Range { int slot, begin, end; int size() const { return end-begin; } };

inline long long magnitude(long long n) { return n<0 ? -n : n; }

// This bound also covers reordered reductions that combine any disjoint subsets.
inline long long arithmetic_bound(long long a,long long b,Arithmetic op) {
  if (op==Arithmetic::multiply) {
    a=std::max(1LL,a);
    b=std::max(1LL,b);
    require(a<=INT_MAX/b,"stdlib_signed_product_outside_domain");
  }
  const auto result=op==Arithmetic::multiply ? a*b : a+b;
  require(result<=INT_MAX,"stdlib_signed_sum_outside_domain");
  return result;
}

template<class Cell>
class Request {
  struct Slot {
    Cell cells[max_cells+1]{};
    bool defined[max_cells+1]{}, observable[max_cells+1]{};
    int size{};
  };
  QJsonArray args_, observations_;
  std::array<Slot,3> slots_{};
  int slots_used_{};
  const char *shape_, *result_;
  int first_return_=-1, second_return_=-1;

  Range range(int first,int last) const {
    const auto a=cursor(first), b=cursor(last);
    require(a.slot==b.slot && a.index<=b.index,"stdlib_unordered_or_crossed_range");
    return {a.slot,a.index,b.index};
  }
  Range extent(int first,int n) const {
    const auto begin=cursor(first);
    require(n<=slots_[begin.slot].size-begin.index,"stdlib_range_exceeds_storage");
    return {begin.slot,begin.index,begin.index+n};
  }
  void read(Range span) const {
    const auto &slot=slots_[span.slot];
    require(std::all_of(slot.defined+span.begin,slot.defined+span.end,[](bool cell){return cell;}),
            "stdlib_read_of_unknown_cell");
  }
  void expose(Range span) {
    auto &slot=slots_[span.slot];
    std::fill(slot.observable+span.begin,slot.observable+span.end,true);
  }
  void copy_destination(Range source,Range destination,int written) {
    require(source.slot!=destination.slot && written<=destination.size(),"stdlib_overlapping_or_short_destination");
    first_return_=destination.slot;
    expose({destination.slot,destination.begin,destination.begin+written});
  }
  long long value(Range span,int i) const { return slots_[span.slot].cells[span.begin+i]; }

  void verify_projection() const {
    for (const auto &entry : observations_) {
      require(entry.isObject(),"stdlib_expected_projection");
      const auto model=entry.toObject();
      const auto path=model.value("path").toString(), kind=model.value("kind").toString();
      if (kind=="buffer_element" && path=="element") {
        const auto slot=integer(model.value("buffer"),0,slots_used_-1);
        const auto index=integer(model.value("index"),0,slots_[slot].size-1);
        require(slots_[slot].observable[index],"stdlib_unproved_mutation_projection");
      } else if (kind=="iterator_offset") {
        const auto expected_slot=path=="return.second" ? second_return_ : first_return_;
        const bool correct=std::string_view(result_)=="pair" ?
            (path=="return.first" || path=="return.second") :
            (std::string_view(result_)=="offset" && path=="return");
        require(correct && expected_slot>=0 && integer(model.value("buffer"),0,slots_used_-1)==expected_slot,
                "stdlib_iterator_result_origin_crossed");
      } else {
        const std::string_view result(result_);
        const bool present=(result=="bool" && kind=="bool" && path=="return") ||
            (result=="int" && kind=="scalar" && path=="return") ||
            (result=="index" && (kind=="scalar" || kind=="npos") && path=="return") ||
            (result=="string" && ((kind=="bytes" && path=="return") || (kind=="scalar" && path=="return.size")));
        require(present,"stdlib_result_projection_crossed");
      }
    }
  }

public:
  Request(const QJsonValue &input,const char *shape,const char *result) : shape_(shape), result_(result) {
    require(input.isObject(),"stdlib_expected_invocation");
    const auto request=input.toObject();
    const auto storage=request.value("storage");
    require(storage.isArray() && storage.toArray().size()<=int(slots_.size()),"stdlib_storage_outside_domain");
    for (const auto &encoded : storage.toArray()) {
      const auto row=encoded.toArray();
      require(encoded.isArray() && row.size()<=max_cells,"stdlib_buffer_outside_domain");
      auto &slot=slots_[slots_used_++];
      slot.size=int(row.size());
      for (int i=0;i<slot.size;++i)
        if (!row[i].isNull()) {
          slot.cells[i]=static_cast<Cell>(integer(row[i],std::numeric_limits<Cell>::min(),std::numeric_limits<Cell>::max()));
          slot.defined[i]=true;
        }
    }
    args_=tuple(request.value("args"),int(std::strlen(shape)));
    for (int i=0;i<args_.size();++i) {
      switch (shape[i]) {
        case 'p': (void)cursor(i); break;
        case 'i': (void)number(i); break;
        case 'b': (void)octet(i); break;
        case 's': case 'c': (void)byte_string(i); break;
        case 'f': require(args_[i].isNull(),"stdlib_callable_is_fixed"); break;
      }
    }
    const auto observed=request.value("observe");
    observations_=observed.toArray();
    require(observed.isArray() && !observations_.empty() && observations_.size()<=max_cells+2,
            "stdlib_projection_count_outside_domain");
  }

  Cursor cursor(int i) const {
    const auto at=tuple(args_[i],2);
    const auto slot=integer(at[0],0,slots_used_-1);
    return {slot,integer(at[1],0,slots_[slot].size)};
  }
  template<class T> T *ptr(int i) {
    const auto at=cursor(i);
    return slots_[at.slot].cells+at.index;
  }
  int number(int i) const { return integer(args_[i],INT_MIN,INT_MAX); }
  char octet(int i) const { return static_cast<char>(integer(args_[i],CHAR_MIN,UCHAR_MAX)); }
  std::string byte_string(int i) const {
    const auto data=bulk_native::bytes_of(args_[i],false);
    return {data.storage.constData(),std::size_t(data.size)};
  }

  void check_call(Guard guard,Arithmetic combine,Arithmetic pair,bool greater) {
    if (guard==Guard::last_search || guard==Guard::substring) {
      const auto text=byte_string(0);
      if (guard==Guard::substring) {
        require(std::size_t(number(1))<=text.size() && number(2)>=-1,"stdlib_substring_position_outside_domain");
      } else {
        if (args_.size()>=3)
          require(number(2)>=-1,"stdlib_search_position_outside_domain");
        if (args_.size()==4)
          require(shape_[1]=='c' && std::size_t(number(3))<=byte_string(1).size()+1,
                  "stdlib_search_count_exceeds_defined_bytes");
      }
      require(slots_used_==0,"stdlib_unexpected_iterator_storage");
      verify_projection();
      return;
    }
    const bool split=guard==Guard::partition_pivot || guard==Guard::sort_prefix;
    const auto source=range(0,split ? 2 : 1);
    if (guard!=Guard::iota)
      read(source);
    first_return_=source.slot;
    if (guard==Guard::two_ranges || guard==Guard::two_range_or_prefix ||
        guard==Guard::pair_fold || guard==Guard::copy_sort_prefix) {
      const auto other=shape_[3]=='p' ? range(2,3) : extent(2,source.size());
      if (guard==Guard::copy_sort_prefix)
        copy_destination(source,other,std::min(source.size(),other.size()));
      else {
        read(other);
        second_return_=other.slot;
        if (guard==Guard::pair_fold) {
          auto bound=magnitude(number(3));
          for (int i=0;i<source.size();++i) {
            const auto product=arithmetic_bound(magnitude(value(source,i)),magnitude(value(other,i)),pair);
            bound=arithmetic_bound(bound,product,combine);
          }
        }
      }
    }
    if (guard==Guard::fold || guard==Guard::scan || guard==Guard::difference) {
      const bool fold=guard==Guard::fold;
      auto bound=fold && shape_[2]!='\0' ? magnitude(number(2)) : 0;
      for (int i=0;i<source.size();++i) {
        const auto current=magnitude(value(source,i));
        if (guard==Guard::difference) {
          if (i>0)
            (void)arithmetic_bound(magnitude(value(source,i-1)),current,combine);
        } else if (!fold && i==0)
          bound=current;
        else
          bound=arithmetic_bound(bound,current,combine);
      }
      if (!fold)
        copy_destination(source,extent(2,source.size()),source.size());
    }
    if (guard==Guard::iota) {
      require(static_cast<long long>(number(2))+source.size()<=INT_MAX,"stdlib_iota_would_overflow");
      expose(source);
    }
    if (split) {
      const auto prefix=range(0,1);
      require(prefix.end<=source.end,"stdlib_middle_exceeds_range");
      if (guard==Guard::sort_prefix)
        expose(prefix);
      else if (prefix.end<source.end)
        expose({source.slot,prefix.end,prefix.end+1});
    }
    if (guard==Guard::remove || guard==Guard::remove_copy ||
        guard==Guard::replace || guard==Guard::replace_copy) {
      const bool copy=guard==Guard::remove_copy || guard==Guard::replace_copy;
      int count=source.size();
      if (guard==Guard::remove || guard==Guard::remove_copy) {
        const auto removed=number(copy ? 3 : 2);
        for (int i=0;i<source.size();++i)
          count-=value(source,i)==removed;
      }
      if (copy)
        copy_destination(source,extent(2,source.size()),count);
      else
        expose({source.slot,source.begin,source.begin+count});
    }
    if (guard==Guard::heap_pop || guard==Guard::heap_sort) {
      require(guard!=Guard::heap_pop || source.size()>0,"stdlib_pop_requires_nonempty_heap");
      for (int i=1;i<source.size();++i) {
        const auto parent=value(source,(i-1)/2), child=value(source,i);
        require(greater ? parent<=child : parent>=child,"stdlib_heap_precondition_failed");
      }
      expose(guard==Guard::heap_pop ? Range{source.slot,source.end-1,source.end} : source);
    }
    verify_projection();
  }

  int pointer_offset(const Cell *value,int slot) const {
    const auto &bound=slots_[slot];
    for (int i=0;i<=bound.size;++i)
      if (value==bound.cells+i)
        return i;
    throw std::runtime_error("stdlib_returned_pointer_outside_slot");
  }

  template<class Result>
  QJsonValue project(const Result &result) const {
    QJsonArray values;
    for (const auto &entry : observations_) {
      const auto model=entry.toObject();
      if (model.value("kind")=="buffer_element") {
        const auto slot=model.value("buffer").toInt(), i=model.value("index").toInt();
        values.append(int(slots_[slot].cells[i]));
      } else if constexpr (std::is_pointer_v<Result>) {
        values.append(pointer_offset(result,first_return_));
      } else if constexpr (std::is_same_v<Result,std::pair<Cell *,Cell *>> ||
                           std::is_same_v<Result,std::pair<const Cell *,const Cell *>>) {
        const bool second=model.value("path")=="return.second";
        values.append(pointer_offset(second ? result.second : result.first,second ? second_return_ : first_return_));
      } else if constexpr (std::is_same_v<Result,std::string>) {
        values.append(model.value("path")=="return.size" ? QJsonValue(int(result.size())) :
                      QJsonValue(QString::fromLatin1(QByteArray::fromStdString(result).toHex())));
      } else if constexpr (std::is_same_v<Result,std::size_t>) {
        require(result==std::string::npos || result<=bulk_native::byte_limit,"stdlib_result_index_outside_domain");
        values.append(result==std::string::npos ? -1 : int(result));
      } else {
        values.append(QJsonValue(result));
      }
    }
    return values;
  }
};

template<class Cell,class Call>
void file(const char *input,const char *output,const char *shape,const char *result,Guard guard,
          Arithmetic combine,Arithmetic pair,bool greater,const Call &call,bool validate_only=false) {
  const auto raw=bulk::read<256*1024>(input);
  QJsonParseError error;
  const auto doc=QJsonDocument::fromJson(QByteArray::fromStdString(raw),&error);
  require(raw.find('\0')==raw.npos && error.error==QJsonParseError::NoError && doc.isArray(),"stdlib_expected_json_batch");
  const auto requests=doc.array();
  require(!requests.empty() && requests.size()<=64,"stdlib_batch_size_outside_domain");
  for (const auto &wire : requests) {
    Request<Cell> request(wire,shape,result);
    request.check_call(guard,combine,pair,greater);
  }
  if (validate_only)
    return;
  QJsonArray values;
  for (const auto &wire : requests) {
    Request<Cell> request(wire,shape,result);
    request.check_call(guard,combine,pair,greater);
    if constexpr (std::is_void_v<decltype(call(request))>) {
      call(request);
      values.append(request.project(0));
    } else
      values.append(request.project(call(request)));
  }
  bulk::output_json(output,QJsonDocument(values).toJson(QJsonDocument::Compact).toStdString()+"\n");
}
} // namespace brick_miner::bulk_stdlib
