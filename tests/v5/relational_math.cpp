#include "relational_math.hpp"
#include <cmath>
#include <iostream>
#include <limits>

int main(int argc,char **argv) {
  using namespace v5;
  try {
    check(argc==2 && Path(argv[1]).is_absolute(),"Pass the absolute path to the verified MPFR library");
    RelationalMath reference(argv[1]);
    const auto duckdb=array({"DOUBLE"});
    const auto postgres=array({"float8"});
    const auto sqrt=[&](const J &types,const J &input,const J &observed) {
      return reference.compare(types,"DOUBLE","Computes the square root of x",array({input}),observed);
    };
    const auto up=[](double n) { return std::nextafter(n,std::numeric_limits<double>::infinity()); };
    const auto edge=up(up(2.0));
    check(sqrt(duckdb,4.0,edge)["agrees"]==true,"A two-ULP deviation should agree");
    check(sqrt(duckdb,4.0,up(edge))["agrees"]==false,"A three-ULP deviation should conflict");
    check(sqrt(duckdb,-4.0,2.0).isNull(),"A non-real result should stay outside scope");
    check(sqrt(duckdb,std::numeric_limits<double>::denorm_min(),0.0).isNull(),
          "A subnormal argument should stay outside scope");
    check(sqrt(array({"FLOAT"}),4.0,2.0).isNull(),"A crossed declared type should stay outside scope");
    const auto degree=reference.compare(postgres,"float8","sine, degrees",array({15.0}),
                                        static_cast<double>((std::sqrt(6.0L)-std::sqrt(2.0L))/4.0L));
    const auto radian=reference.compare(duckdb,"DOUBLE","Computes the sin of x",array({15.0}),degree["value"]);
    check(degree["agrees"]==true && radian["agrees"]==false &&
          degree["semantic_group"]!=radian["semantic_group"],"Degrees and radians must stay distinct");
    check(RelationalMath::semantic_group("return the sine of X, where X is given in radians")==
          radian["semantic_group"].asString(),"Reviewed radian contract should match its SQL peer");
    check(RelationalMath::semantic_group("sine after rounding each argument").empty(),
          "Unrecognized descriptions should stay outside scope");
    std::cout<<"Independent binary64 math controls passed\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
