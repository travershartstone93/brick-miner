#include "category_discovery.hpp"
#include "database.hpp"
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
constexpr auto version = "unllm.qualified-category-discovery/1";
constexpr auto class_version = "unllm.qualified-category-discovery/2";
const Path pack = "packs/qualified-categories", shard = pack / "shard-000.sqlite";
const Path facts = "category-facts", rules = "category-rules.dl";
constexpr auto role_prefix = "category/";
constexpr auto marker = "categorymembership";
constexpr auto rules_pin = "eb0394a4acbf631fc981759534cb93d59dba4d24cc505684d3f916398734b4b7";
constexpr auto class_rules_pin = "1709fa716773e8c8ab84311853a206ff11463a538b59ebfbd105c4d1fd99385a";
constexpr auto class_target = "unllm:category-class:";
using Rows = std::vector<Strings>;
using Tables = std::map<std::string, Rows>;
const std::map<std::string, std::string> schema{
    {"category_node", "CREATE TABLE category_node(id TEXT PRIMARY KEY,label TEXT NOT NULL)"},
    {"category_parent", "CREATE TABLE category_parent(child TEXT NOT NULL REFERENCES category_node(id),parent TEXT NOT NULL REFERENCES category_node(id),PRIMARY KEY(child,parent))"},
    {"category_alias", "CREATE TABLE category_alias(alias TEXT NOT NULL,category TEXT NOT NULL REFERENCES category_node(id),PRIMARY KEY(alias,category))"},
    {"category_direct", "CREATE TABLE category_direct(category TEXT NOT NULL REFERENCES category_node(id),view TEXT NOT NULL,logical_id TEXT NOT NULL,PRIMARY KEY(category,view,logical_id),FOREIGN KEY(view,logical_id) REFERENCES binding_category(view,logical_id))"},
    {"category_ancestor", "CREATE VIEW category_ancestor AS WITH RECURSIVE path(child,ancestor) AS (SELECT child,parent FROM category_parent UNION SELECT p.child,e.parent FROM path p JOIN category_parent e ON e.child=p.ancestor) SELECT * FROM path"},
    {"category_membership", "CREATE VIEW category_membership AS WITH members(category,view,logical_id) AS (SELECT category,view,logical_id FROM category_direct UNION SELECT a.ancestor,d.view,d.logical_id FROM category_direct d JOIN category_ancestor a ON a.child=d.category) SELECT m.*,b.binding_sha256,b.contract_sha256 FROM members m JOIN binding_category b USING(view,logical_id)"}};
const std::map<std::string, std::string> class_category_sql{
    {"category_class_source", "CREATE TABLE category_class_source(provider TEXT NOT NULL PRIMARY KEY REFERENCES class_binding(provider),implementation_sha256 TEXT NOT NULL)"},
    {"category_class_direct", "CREATE TABLE category_class_direct(category TEXT NOT NULL REFERENCES category_node(id),provider TEXT NOT NULL REFERENCES category_class_source(provider),PRIMARY KEY(category,provider))"},
    {"category_class_identity", "CREATE VIEW category_class_identity AS SELECT b.provider,b.type AS cpp_type,b.header,s.implementation_sha256,b.contract_hash AS contract_sha256 FROM category_class_source s JOIN class_binding b USING(provider) WHERE b.level='ordinary-header-tested'"},
    {"category_class_membership", "CREATE VIEW category_class_membership AS WITH members(category,provider) AS (SELECT category,provider FROM category_class_direct UNION SELECT a.ancestor,d.provider FROM category_class_direct d JOIN category_ancestor a ON a.child=d.category) SELECT m.*,c.cpp_type,c.header,c.implementation_sha256,c.contract_sha256 FROM members m JOIN category_class_identity c USING(provider)"}};

std::string label_slug(const std::string &value) {
  std::string slug;
  bool separated = false;
  for (const char ch : value) {
    if (ch == ' ' || ch == '-' || ch == '_') {
      separated = true;
      continue;
    }
    const char folded = ch >= 'A' && ch <= 'Z' ? char(ch - 'A' + 'a') : ch;
    check((folded >= 'a' && folded <= 'z') || (folded >= '0' && folded <= '9'),
          "Unsupported category label requires reviewed vocabulary mapping: " + value);
    if (separated && !slug.empty())
      slug += '_';
    slug += folded;
    separated = false;
  }
  check(!slug.empty(), "Empty category label");
  return slug;
}

std::string label_words(std::string slug) {
  std::replace(slug.begin(), slug.end(), '_', ' ');
  return slug;
}

Tables category_graph(const Path &package, const Rows &bindings, const Rows &facets,
                      const J &classes, bool include_classes) {
  const auto families = load(package / "vocabulary.json")["primary_families"];
  std::map<Strings, Strings> technical, applications;
  for (const auto &facet : facets) {
    const Strings key{facet[0], facet[1]};
    if (facet[2] == "technical_hierarchy")
      technical[key].push_back(facet[3]);
    if (facet[2] == "application")
      applications[key].push_back(facet[3]);
  }
  std::map<std::string, std::string> nodes;
  std::set<Strings> parents, aliases, direct;
  const auto add_node = [&](const std::string &id, const std::string &label) {
    const auto [node, inserted] = nodes.emplace(id, label);
    check(inserted || node->second == label, "Conflicting declared labels for category " + id);
    aliases.insert({label, id});
    aliases.insert({label_words(label_slug(label)), id});
  };
  const auto add_memberships = [&](std::set<Strings> &members, const Strings &key,
                                   const std::string &family, const Strings &hierarchy,
                                   const Strings &application) {
    check(families.isMember(family), "Unknown category primary family: " + family);
    const auto add_member = [&](const std::string &category) {
      Strings member{category};
      member.insert(member.end(), key.begin(), key.end());
      members.insert(member);
    };
    const auto root = "technical/" + family;
    add_node(root, family);
    bool has_path = false;
    for (const auto &label : hierarchy) {
      if (label == family)
        continue;
      if (families.isMember(label)) {
        const auto id = "technical/" + label;
        add_node(id, label);
        add_member(id);
        continue;
      }
      const auto id = root + "/" + label_slug(label);
      add_node(id, label);
      parents.insert({id, root});
      add_member(id);
      has_path = true;
    }
    if (!has_path)
      add_member(root);
    for (const auto &label : application) {
      const auto id = "application/" + label_slug(label);
      add_node(id, label);
      add_member(id);
    }
  };
  for (const auto &row : bindings) {
    const Strings key{row[0], row[1]};
    add_memberships(direct, key, row[9], technical[key], applications[key]);
  }
  Tables graph;
  if (include_classes) {
    const auto labels = [](const J &contract, const char *facet) {
      Strings names;
      const auto &values = contract["facets"][facet];
      check(values.isArray(), std::string("Missing class category facet: ") + facet);
      for (const auto &value : values) {
        check(value.isString(), std::string("Invalid class category facet: ") + facet);
        names.push_back(value.asString());
      }
      return names;
    };
    std::set<Strings> class_direct;
    std::set<std::string> providers;
    Rows sources, identities;
    for (const auto &contract : classes) {
      const auto provider = contract["provider_id"].asString();
      check(!provider.empty() && provider.find('/') == provider.npos && providers.insert(provider).second &&
                contract["interface"]["kind"] == "library-class" &&
                contract["qualification"]["level"] == "ordinary-header-tested",
            "Invalid qualified class category identity: " + provider);
      const auto header = project_file(package / "bundle", contract["source"]["header"].asString());
      const auto implementation = digest(header);
      check(contract["source"]["implementation_sha256"] == implementation,
            "Class category implementation differs from the pinned header: " + provider);
      sources.push_back({provider, implementation});
      identities.push_back({provider, contract["interface"]["type"].asString(),
                            contract["interface"]["header"].asString(), implementation, sha(dump(contract))});
      add_memberships(class_direct, {provider}, contract["primary_family"].asString(),
                      labels(contract, "technical_hierarchy"), labels(contract, "application"));
    }
    std::sort(sources.begin(), sources.end());
    std::sort(identities.begin(), identities.end());
    graph["category_class_source"] = std::move(sources);
    graph["category_class_direct"] = Rows(class_direct.begin(), class_direct.end());
    graph["category_class_identity"] = std::move(identities);
  }
  for (const auto &[id, label] : nodes)
    graph["category_node"].push_back({id, label});
  graph["category_alias"] = Rows(aliases.begin(), aliases.end());
  graph["category_parent"] = Rows(parents.begin(), parents.end());
  graph["category_direct"] = Rows(direct.begin(), direct.end());
  return graph;
}

Rows category_ancestors(Database &db) {
  auto rows = db.query("SELECT child,ancestor FROM category_ancestor ORDER BY 1,2");
  for (const auto &row : rows)
    check(row[0] != row[1], "Category hierarchy contains a cycle: " + row[0]);
  return rows;
}

Rows category_members(Database &db) {
  return db.query("SELECT * FROM category_membership ORDER BY 1,2,3,4,5");
}

Rows class_identities(Database &db) {
  return db.query("SELECT * FROM category_class_identity ORDER BY provider");
}

Rows class_members(Database &db) {
  return db.query("SELECT * FROM category_class_membership ORDER BY 1,2,3,4,5,6");
}

Rows class_alias_members(Database &db) {
  return db.query("SELECT a.alias,c.* FROM category_class_membership c JOIN category_alias a "
                  "USING(category) ORDER BY 1,2,3,4,5,6,7");
}

std::string relation(const Rows &rows) {
  std::string data;
  for (const auto &row : rows) {
    for (const auto &cell : row)
      check(cell.find_first_of("\t\r\n") == cell.npos && cell.find('\0') == cell.npos,
            "Invalid category relation field");
    data += join(row, "\t") + "\n";
  }
  return data;
}

std::string sorted_lines(const std::string &data) {
  std::istringstream input(data);
  Strings lines;
  for (std::string line; std::getline(input, line);)
    lines.push_back(line);
  std::sort(lines.begin(), lines.end());
  return lines.empty() ? "" : join(lines, "\n") + "\n";
}

std::map<std::string, std::string> category_relations(Database &db, bool include_classes) {
  std::map<std::string, std::string> relations{{"BindingKey.facts", relation(db.query(
               "SELECT view,logical_id,binding_sha256,contract_sha256 FROM binding_category ORDER BY 1,2"))},
          {"DirectCategory.facts", relation(db.query("SELECT * FROM category_direct ORDER BY 1,2,3"))},
          {"ParentCategory.facts", relation(db.query("SELECT * FROM category_parent ORDER BY 1,2"))},
          {"CategoryAncestor.csv", relation(category_ancestors(db))},
          {"CategoryMembership.csv", relation(category_members(db))}};
  if (include_classes) {
    relations["CategoryAlias.facts"] = relation(db.query("SELECT * FROM category_alias ORDER BY 1,2"));
    relations["ClassKey.facts"] = relation(class_identities(db));
    relations["DirectClassCategory.facts"] = relation(db.query("SELECT * FROM category_class_direct ORDER BY 1,2"));
    relations["ClassCategoryMembership.csv"] = relation(class_members(db));
    relations["ClassCategoryAlias.csv"] = relation(class_alias_members(db));
  }
  return relations;
}

struct CategoryShard {
  Rows docs, passages;
};

CategoryShard category_shard(Database &db, bool include_classes) {
  CategoryShard result;
  const auto bindings = db.query("SELECT view,logical_id,binding_id,binding_sha256,contract_sha256 FROM binding_category ORDER BY 1,2");
  std::map<Strings, std::string> doc_ids;
  for (const auto &row : bindings) {
    const auto doc = std::to_string(result.docs.size() + 1);
    doc_ids[{row[0], row[1]}] = doc;
    result.docs.push_back({doc, row[2], "unllm:category-binding:" + join({row[0], row[1], row[3], row[4]}, "/")});
  }
  std::map<std::string, Strings> terms;
  for (const auto &row : db.query("SELECT category,alias FROM category_alias ORDER BY 1,2"))
    terms[row[0]].push_back(row[1]);
  const auto add_passage = [&](const std::string &category, const std::string &doc) {
    auto words = category;
    std::replace(words.begin(), words.end(), '/', ' ');
    const auto pid = std::to_string(result.passages.size() + 1);
    const auto text = join({marker, category, label_words(words), join(terms.at(category), " ")}, " ");
    result.passages.push_back({pid, doc, role_prefix + category, category, text});
  };
  for (const auto &row : category_members(db))
    add_passage(row[0], doc_ids.at({row[1], row[2]}));
  if (include_classes) {
    std::map<std::string, std::string> class_docs;
    for (const auto &row : class_identities(db)) {
      const auto doc = std::to_string(result.docs.size() + 1);
      class_docs[row[0]] = doc;
      result.docs.push_back({doc, row[0] + " " + row[1], class_target + join({row[0], row[3], row[4]}, "/")});
    }
    for (const auto &row : class_members(db))
      add_passage(row[0], class_docs.at(row[1]));
  }
  return result;
}

J sorted_index_inventory(const Path &package) {
  const auto inventory = load(package / pack / "tantivy/.managed.json");
  check(inventory.isArray() && !inventory.empty(), "Invalid category index file inventory");
  std::set<std::string> names;
  for (const auto &entry : inventory)
    check(entry.isString() && names.insert(entry.asString()).second,
          "Invalid or duplicate managed category index file");
  return string_array(Strings(names.begin(), names.end()));
}

void check_shard(const Path &package, Database &db, bool include_classes) {
  const auto expected = category_shard(db, include_classes);
  Database source(package / shard, true);
  source.script("PRAGMA trusted_schema=OFF");
  check(source.query("SELECT doc_id,title,url FROM docs ORDER BY doc_id") == expected.docs &&
            source.query("SELECT pid,doc_id,role,section,text FROM passages ORDER BY pid") == expected.passages &&
            source.query("SELECT value FROM meta WHERE key='passages'") == Rows{{std::to_string(expected.passages.size())}},
        "Category lexical source differs from admitted membership or aliases");
  Json::UInt64 count = 0;
  const auto meta = load(package / pack / "tantivy/meta.json");
  for (const auto &segment : meta["segments"]) {
    const auto total = segment["max_doc"].asUInt64();
    const auto deleted = segment["deletes"].get("num_deleted_docs", 0).asUInt64();
    check(deleted <= total, "Invalid category index segment count");
    count += total - deleted;
  }
  check(count == expected.passages.size(), "Category index passage count differs from admitted membership");
  if (include_classes)
    check(load(package / pack / "tantivy/.managed.json") == sorted_index_inventory(package),
          "Category index file inventory is not in canonical order");
}

Path souffle() { return main_repo / ".deps/bin/souffle"; }
} // namespace

J category_discovery_interface(bool include_classes) {
  auto view = object({{"version", include_classes ? class_version : version}, {"lexical_pack", pack.generic_string()},
                 {"facts", facts.generic_string()}, {"rules", rules.generic_string()},
                 {"nodes", "category_node"}, {"parents", "category_parent"},
                 {"aliases", "category_alias"}, {"direct", "category_direct"},
                 {"membership", "category_membership"}, {"lexical_role_prefix", role_prefix},
                 {"lexical_query", marker}});
  if (include_classes) {
    view["class_identity"] = "category_class_identity";
    view["class_direct"] = "category_class_direct";
    view["class_membership"] = "category_class_membership";
    view["class_logic_relation"] = "ClassCategoryMembership";
    view["class_alias_logic_relation"] = "ClassCategoryAlias";
    view["class_lexical_target_prefix"] = class_target;
  }
  return view;
}

bool category_discovery_member(const std::string &path) {
  return path == rules.generic_string() || path.starts_with("category-facts/") ||
         path.starts_with("packs/qualified-categories/");
}

void build_category_discovery(const Path &package, const Rows &bindings, const Rows &facets, const J &classes) {
  const auto graph = category_graph(package, bindings, facets, classes, true);
  Database db(package / "contracts.sqlite");
  db.script("PRAGMA foreign_keys=ON; BEGIN");
  for (const auto *name : {"category_node", "category_parent", "category_alias", "category_direct",
                            "category_ancestor", "category_membership"})
    db.script(schema.at(name));
  for (const auto *name : {"category_class_source", "category_class_direct",
                            "category_class_identity", "category_class_membership"})
    db.script(class_category_sql.at(name));
  for (const auto &row : graph.at("category_node")) db.insert("INSERT INTO category_node VALUES(?,?)", row);
  for (const auto &row : graph.at("category_parent")) db.insert("INSERT INTO category_parent VALUES(?,?)", row);
  for (const auto &row : graph.at("category_alias")) db.insert("INSERT INTO category_alias VALUES(?,?)", row);
  for (const auto &row : graph.at("category_direct")) db.insert("INSERT INTO category_direct VALUES(?,?,?)", row);
  for (const auto &row : graph.at("category_class_source"))
    db.insert("INSERT INTO category_class_source VALUES(?,?)", row);
  for (const auto &row : graph.at("category_class_direct"))
    db.insert("INSERT INTO category_class_direct VALUES(?,?)", row);
  db.script("COMMIT");

  fs::create_directory(package / facts);
  const auto relations = category_relations(db, true);
  for (const auto &[name, data] : relations)
    if (name.ends_with(".facts"))
      save(package / facts / name, data);
  save(package / rules, bytes(v5_root() / rules) + bytes(v5_root() / "category-class-rules.dl"));
  check(digest(package / rules) == class_rules_pin, "Category rules differ from version 2");
  run({souffle(), "-F", package / facts, "-D", package / facts, package / rules});
  for (const auto &[name, data] : relations) {
    if (!name.ends_with(".csv"))
      continue;
    check(sorted_lines(bytes(package / facts / name)) == data, "Staged Soufflé category set differs: " + name);
    save(package / facts / name, data);
  }

  const auto content = category_shard(db, true);
  fs::create_directories(package / pack);
  {
    Database source(package / shard);
    source.script("BEGIN; CREATE TABLE meta(key TEXT PRIMARY KEY,value TEXT);"
                  "CREATE TABLE docs(doc_id INTEGER PRIMARY KEY,title TEXT,url TEXT);"
                  "CREATE TABLE passages(pid INTEGER PRIMARY KEY,doc_id INTEGER,role TEXT,section TEXT,text TEXT);");
    source.insert("INSERT INTO meta VALUES('passages',?)", {std::to_string(content.passages.size())});
    for (const auto &row : content.docs) source.insert("INSERT INTO docs VALUES(?,?,?)", row);
    for (const auto &row : content.passages) source.insert("INSERT INTO passages VALUES(?,?,?,?,?)", row);
    source.script("COMMIT");
  }
  const auto indexer = tantivy_reference() / "unllm_index";
  check(load(package / "cross-check.json")["tantivy_binary"] == digest(indexer),
        "Category discovery requires the parent Tantivy indexer");
  run({"env", "-u", "HOME", indexer, package / pack, "--threads", "1", "--heap-mb", "32"});
  write(package / pack / "tantivy/.managed.json", sorted_index_inventory(package));
}

void verify_category_discovery(const Path &package, const Rows &bindings, const Rows &facets,
                               const J &classes, bool include_classes) {
  Database db(package / "contracts.sqlite", true);
  db.script("PRAGMA trusted_schema=OFF");
  Rows ddl;
  for (const auto &[name, sql] : schema)
    ddl.push_back({name, sql});
  if (include_classes)
    for (const auto &[name, sql] : class_category_sql)
      ddl.push_back({name, sql});
  std::sort(ddl.begin(), ddl.end());
  check(db.query("SELECT name,sql FROM sqlite_schema WHERE (name GLOB 'category_*' OR tbl_name GLOB 'category_*') AND sql IS NOT NULL ORDER BY name") == ddl,
        "Unexpected category discovery SQL schema");
  const auto expected = category_graph(package, bindings, facets, classes, include_classes);
  for (const auto &[table, rows] : expected) {
    const auto order = table == "category_direct" ? "1,2,3" : "1,2";
    check(db.query("SELECT * FROM " + table + " ORDER BY " + order) == rows,
          "Category membership, path or alias differs from admitted contracts: " + table);
  }
  check(db.query("PRAGMA foreign_key_check(category_direct)").empty(), "Unbound exact category member");
  if (include_classes)
    check(db.query("PRAGMA foreign_key_check(category_class_direct)").empty() &&
              db.query("PRAGMA foreign_key_check(category_class_source)").empty(),
          "Unbound exact class category member");
  check(digest(package / rules) == (include_classes ? class_rules_pin : rules_pin),
        "Category rules differ from their pinned version");
  const auto relations = category_relations(db, include_classes);
  Strings names;
  for (const auto &[name, data] : relations) {
    names.push_back(name);
    check(bytes(package / facts / name) == data,
          "Category relation differs from admitted membership: " + name);
  }
  check(tree_hashes(package / facts).getMemberNames() == names, "Unexpected category relation file set");
  check_shard(package, db, include_classes);
}

J review_category_discovery(const Path &package, const Path &work) {
  const bool include_classes = load(package / "manifest.json")["interfaces"]["category_discovery"] ==
                               category_discovery_interface();
  Database db(package / "contracts.sqlite", true);
  db.script("PRAGMA trusted_schema=OFF");
  const auto deduced = work / "category-deduced";
  fs::create_directory(deduced);
  run({souffle(), "-F", package / facts, "-D", deduced, package / rules});
  auto digests = object();
  for (const auto &[name, data] : category_relations(db, include_classes)) {
    if (!name.ends_with(".csv"))
      continue;
    check(sorted_lines(bytes(deduced / name)) == data, "Live Soufflé category set differs: " + name);
    digests[name] = sha(data);
  }
  const auto library = tantivy_reference() / "libunllm_search.a";
  const auto fixture = v5_root() / "fixtures/tantivy-category-query.cpp";
  check(load(package / "cross-check.json")["query_library"] == digest(library),
        "Category discovery requires the parent Tantivy reader");
  const auto reader = work / "category-query";
  run({"c++", "-std=c++17", fixture, library, "-ldl", "-lpthread", "-lm", "-o", reader});
  const auto content = category_shard(db, include_classes);
  std::map<std::string, Strings> pids;
  for (const auto &row : content.passages)
    pids[row[3]].push_back(row[0] + "\t" + row[1]);
  const auto limit = std::to_string(content.docs.size() + 1);
  const auto index = package / pack / "tantivy";
  for (const auto &[category, expected] : pids) {
    check(run({reader, index, role_prefix + category, marker, limit}) == join(expected, "\n") + "\n",
          "Live Tantivy category member set differs: " + category);
    check(run({reader, index, role_prefix + category, category, limit}) == join(expected, "\n") + "\n",
          "Live Tantivy category path term differs: " + category);
  }
  const auto aliases = db.query("SELECT alias,category FROM category_alias ORDER BY 1,2");
  for (const auto &row : aliases)
    check(run({reader, index, role_prefix + row[1], row[0], limit}) == join(pids.at(row[1]), "\n") + "\n",
          "Live Tantivy category alias member set differs: " + row[0]);
  check(run({reader, index, "category/unregistered", marker, limit}).empty(),
        "Unregistered category returned lexical members");
  const auto classes = include_classes ? class_identities(db).size() : 0;
  auto receipt = object({{"schema", include_classes ? class_version : version}, {"categories", Json::UInt64(pids.size())},
                               {"aliases", Json::UInt64(aliases.size())},
                               {"exact_bindings", Json::UInt64(content.docs.size() - classes)},
                               {"memberships", Json::UInt64(content.passages.size())},
                               {"souffle_relations_sha256", digests}, {"souffle_sha256", digest(souffle())},
                               {"tantivy_reader_sha256", digest(reader)}, {"reader_source_sha256", digest(fixture)},
                               {"shard_sha256", digest(package / shard)}});
  if (include_classes) {
    const auto class_count = class_members(db).size();
    receipt["qualified_classes"] = Json::UInt64(classes);
    receipt["class_memberships"] = Json::UInt64(class_count);
    receipt["class_alias_memberships"] = Json::UInt64(class_alias_members(db).size());
    receipt["row_memberships"] = Json::UInt64(content.passages.size() - class_count);
  }
  write(work / "category-review.json", receipt);
  fs::remove(reader);
  return receipt;
}
} // namespace v5
