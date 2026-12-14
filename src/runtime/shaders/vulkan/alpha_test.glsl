/* Native per-draw raster values, sharing the vertex uniform allocation. */
layout(set=0,binding=0,std140) uniform RasterInputs {
 vec4 first_transform[4],final_transform[4];
 vec4 viewport_scale,viewport_bias,target_extent;
 uvec4 alpha_test;
 vec4 texture_extent,fog_parameters;uvec4 fog_control;vec4 fog_color;
} raster;
bool native_alpha_pass(float alpha){
 if(raster.alpha_test.x==0u)return true;
 precise float reference=float(raster.alpha_test.z)/255.0;
 switch(raster.alpha_test.y){
 case 0u:return false;
 case 1u:return alpha<reference;
 case 2u:return alpha==reference;
 case 3u:return alpha<=reference;
 case 4u:return alpha>reference;
 case 5u:return alpha!=reference;
 case 6u:return alpha>=reference;
 case 7u:return true;
 }
 return false;
}
