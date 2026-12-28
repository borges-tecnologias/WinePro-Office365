/*
 * ECMAScript Internationalization API
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */


#include "jscript.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(jscript);

/* shortcut: the user locale is always used, store locales and options in the instances once an application needs them */

static HRESULT Intl_supportedLocalesOf(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    UINT32 i, length = 0, count = 0;
    jsdisp_t *locales = NULL, *array;
    const WCHAR *name;
    jsstr_t *str;
    jsval_t val;
    HRESULT hres;

    TRACE("\n");

    if(argc && is_object_instance(argv[0]) && (locales = to_jsdisp(get_object(argv[0])))) {
        hres = jsdisp_propget_name(locales, L"length", &val);
        if(FAILED(hres))
            return hres;
        hres = to_uint32(ctx, val, &length);
        jsval_release(val);
        if(FAILED(hres))
            return hres;
    }else if(argc && is_string(argv[0])) {
        length = 1;
    }

    hres = create_array(ctx, 0, &array);
    if(FAILED(hres))
        return hres;

    for(i = 0; i < length; i++) {
        if(locales) {
            hres = jsdisp_get_idx(locales, i, &val);
            if(hres == DISP_E_UNKNOWNNAME) {
                hres = S_OK;
                continue;
            }
        }else {
            hres = jsval_copy(argv[0], &val);
        }
        if(FAILED(hres))
            break;

        hres = to_flat_string(ctx, val, &str, &name);
        jsval_release(val);
        if(FAILED(hres))
            break;

        if(*name && IsValidLocaleName(name))
            hres = jsdisp_propput_idx(array, count++, jsval_string(str));
        jsstr_release(str);
        if(FAILED(hres))
            break;
    }

    if(SUCCEEDED(hres) && r)
        *r = jsval_obj(array);
    else
        jsdisp_release(array);
    return hres;
}

static HRESULT Intl_resolvedOptions(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    jsdisp_t *options;
    jsstr_t *str;
    HRESULT hres;

    TRACE("\n");

    if(!r)
        return S_OK;

    if(!GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)))
        return HRESULT_FROM_WIN32(GetLastError());

    if(!(str = jsstr_alloc(locale)))
        return E_OUTOFMEMORY;

    hres = create_object(ctx, NULL, &options);
    if(SUCCEEDED(hres)) {
        hres = jsdisp_propput_name(options, L"locale", jsval_string(str));
        if(SUCCEEDED(hres))
            *r = jsval_obj(options);
        else
            jsdisp_release(options);
    }
    jsstr_release(str);
    return hres;
}

static HRESULT Collator_compare(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    const WCHAR *x, *y;
    jsstr_t *xs, *ys;
    HRESULT hres;

    TRACE("\n");

    hres = to_flat_string(ctx, argc ? argv[0] : jsval_undefined(), &xs, &x);
    if(FAILED(hres))
        return hres;

    hres = to_flat_string(ctx, argc > 1 ? argv[1] : jsval_undefined(), &ys, &y);
    if(SUCCEEDED(hres)) {
        if(r)
            *r = jsval_number(CompareStringEx(LOCALE_NAME_USER_DEFAULT, 0, x, jsstr_length(xs), y, jsstr_length(ys),
                                              NULL, NULL, 0) - CSTR_EQUAL);
        jsstr_release(ys);
    }
    jsstr_release(xs);
    return hres;
}

static HRESULT DateTimeFormat_format(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    BOOL now = !argc || is_undefined(argv[0]);
    jsval_t arg, date;
    double time;
    HRESULT hres;

    TRACE("\n");

    if(!now) {
        hres = to_number(ctx, argv[0], &time);
        if(FAILED(hres))
            return hres;
        arg = jsval_number(time);
    }

    hres = jsdisp_call_value(ctx->date_constr, jsval_undefined(), DISPATCH_CONSTRUCT, now ? 0 : 1, &arg, &date);
    if(FAILED(hres))
        return hres;

    hres = jsdisp_call_name(to_jsdisp(get_object(date)), L"toLocaleDateString", DISPATCH_METHOD, 0, NULL, r);
    jsval_release(date);
    return hres;
}

static HRESULT NumberFormat_format(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    jsstr_t *str;
    double val;
    HRESULT hres;

    TRACE("\n");

    hres = to_number(ctx, argc ? argv[0] : jsval_undefined(), &val);
    if(FAILED(hres) || !r)
        return hres;

    hres = localize_number(ctx, val, TRUE, &str);
    if(SUCCEEDED(hres))
        *r = jsval_string(str);
    return hres;
}

static const builtin_prop_t IntlConstr_props[] = {
    {L"supportedLocalesOf", Intl_supportedLocalesOf, PROPF_METHOD|1}
};

static const builtin_info_t IntlConstr_info = {
    .class     = JSCLASS_FUNCTION,
    .call      = Function_value,
    .props_cnt = ARRAY_SIZE(IntlConstr_props),
    .props     = IntlConstr_props,
};

static const builtin_info_t Intl_info = {
    .class = JSCLASS_OBJECT,
};

static HRESULT create_intl_instance(script_ctx_t *ctx, jsdisp_t *prototype, WORD flags, unsigned argc, jsval_t *r)
{
    jsdisp_t *obj;
    HRESULT hres;

    if(flags != DISPATCH_METHOD && flags != DISPATCH_CONSTRUCT) {
        FIXME("unimplemented flags %x\n", flags);
        return E_NOTIMPL;
    }

    if(argc)
        FIXME("ignoring locales and options\n");
    if(!r)
        return S_OK;

    hres = create_dispex(ctx, &Intl_info, prototype, &obj);
    if(SUCCEEDED(hres))
        *r = jsval_obj(obj);
    return hres;
}

static const builtin_prop_t Collator_props[] = {
    {L"compare",         Collator_compare, PROPF_METHOD|2},
    {L"resolvedOptions", Intl_resolvedOptions, PROPF_METHOD}
};

static const builtin_info_t Collator_prototype_info = {
    .class     = JSCLASS_OBJECT,
    .props_cnt = ARRAY_SIZE(Collator_props),
    .props     = Collator_props,
};

static HRESULT Collator_constructor(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    TRACE("\n");
    return create_intl_instance(ctx, ctx->collator_prototype, flags, argc, r);
}

static const builtin_prop_t DateTimeFormat_props[] = {
    {L"format",          DateTimeFormat_format, PROPF_METHOD|1},
    {L"resolvedOptions", Intl_resolvedOptions, PROPF_METHOD}
};

static const builtin_info_t DateTimeFormat_prototype_info = {
    .class     = JSCLASS_OBJECT,
    .props_cnt = ARRAY_SIZE(DateTimeFormat_props),
    .props     = DateTimeFormat_props,
};

static HRESULT DateTimeFormat_constructor(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    TRACE("\n");
    return create_intl_instance(ctx, ctx->datetimeformat_prototype, flags, argc, r);
}

static const builtin_prop_t NumberFormat_props[] = {
    {L"format",          NumberFormat_format, PROPF_METHOD|1},
    {L"resolvedOptions", Intl_resolvedOptions, PROPF_METHOD}
};

static const builtin_info_t NumberFormat_prototype_info = {
    .class     = JSCLASS_OBJECT,
    .props_cnt = ARRAY_SIZE(NumberFormat_props),
    .props     = NumberFormat_props,
};

static HRESULT NumberFormat_constructor(script_ctx_t *ctx, jsval_t vthis, WORD flags, unsigned argc, jsval_t *argv,
        jsval_t *r)
{
    TRACE("\n");
    return create_intl_instance(ctx, ctx->numberformat_prototype, flags, argc, r);
}

static HRESULT define_intl_constructor(script_ctx_t *ctx, jsdisp_t *intl, const WCHAR *name, builtin_invoke_t invoke,
        const builtin_info_t *prototype_info, jsdisp_t **prototype)
{
    jsdisp_t *constructor;
    HRESULT hres;

    hres = create_dispex(ctx, prototype_info, ctx->object_prototype, prototype);
    if(FAILED(hres))
        return hres;

    hres = create_builtin_constructor(ctx, invoke, name, &IntlConstr_info, PROPF_CONSTR, *prototype, &constructor);
    if(FAILED(hres))
        return hres;

    hres = jsdisp_define_data_property(intl, name, PROPF_CONFIGURABLE | PROPF_WRITABLE, jsval_obj(constructor));
    jsdisp_release(constructor);
    return hres;
}

HRESULT init_intl(script_ctx_t *ctx)
{
    jsdisp_t *intl;
    HRESULT hres;

    if(ctx->version < SCRIPTLANGUAGEVERSION_ES6)
        return S_OK;

    hres = create_object(ctx, NULL, &intl);
    if(FAILED(hres))
        return hres;

    hres = define_intl_constructor(ctx, intl, L"Collator", Collator_constructor,
                                   &Collator_prototype_info, &ctx->collator_prototype);
    if(SUCCEEDED(hres))
        hres = define_intl_constructor(ctx, intl, L"DateTimeFormat", DateTimeFormat_constructor,
                                       &DateTimeFormat_prototype_info, &ctx->datetimeformat_prototype);
    if(SUCCEEDED(hres))
        hres = define_intl_constructor(ctx, intl, L"NumberFormat", NumberFormat_constructor,
                                       &NumberFormat_prototype_info, &ctx->numberformat_prototype);
    if(SUCCEEDED(hres))
        hres = jsdisp_define_data_property(ctx->global, L"Intl", PROPF_CONFIGURABLE | PROPF_WRITABLE, jsval_obj(intl));
    jsdisp_release(intl);
    return hres;
}
